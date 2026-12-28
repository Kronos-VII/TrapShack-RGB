// TrapShack Fan Control engine: entry point, local pipe API and log.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
//
//   TrapShackFans.exe --config <path\fans.json> [--parent <pid>]
//
// Started and watched by the TrapShack RGB background service. When the
// service (the parent) goes away, the fans go back to the BIOS and this exits.

using System;
using System.Diagnostics;
using System.IO;
using System.IO.Pipes;
using System.Security.AccessControl;
using System.Security.Principal;
using System.Text;
using System.Text.Json.Nodes;
using System.Threading;
using System.Threading.Tasks;

namespace TrapShackFans
{
    static class Program
    {
        public const string PipeName = "TrapShackFans";
        const int ExchangeLimitMs    = 3000;

        static int Main(string[] args)
        {
            string config = null;
            int    parent = 0;

            for(int i = 0; i < args.Length; i++)
            {
                if(args[i] == "--config" && i + 1 < args.Length) config = args[++i];
                else if(args[i] == "--parent" && i + 1 < args.Length) int.TryParse(args[++i], out parent);
            }

            if(args.Length > 0 && args[0] == "--self-test")
            {
                return FanEngine.SelfTest(new Log(Path.Combine(Path.GetTempPath(), "trapshack-fans-selftest.log")));
            }

            if(config == null)
            {
                config = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "fans.json");
            }

            var log = new Log(Path.ChangeExtension(config, ".log"));

            using(var single = new Mutex(true, @"Global\TrapShackFansEngine", out bool first))
            {
                if(!first)
                {
                    log.Write("Already running");
                    return 2;
                }

                var engine = new FanEngine(config, log);
                var stop   = new ManualResetEvent(false);

                AppDomain.CurrentDomain.ProcessExit        += (s, e) => engine.Release();
                AppDomain.CurrentDomain.UnhandledException += (s, e) => { log.Write("Crash: " + e.ExceptionObject); engine.Release(); };

                // The service is our lifeline: if it goes, so do we (fans back to BIOS)
                if(parent > 0)
                {
                    var watchdog = new Thread(() =>
                    {
                        try
                        {
                            using(Process p = Process.GetProcessById(parent))
                            {
                                p.WaitForExit();
                            }
                        }
                        catch(Exception) { }

                        log.Write("Service went away, stopping");
                        stop.Set();
                    });
                    watchdog.IsBackground = true;
                    watchdog.Start();
                }

                log.Write("TrapShack Fan Control starting");

                // Answer the app straight away ("starting") while the sensors are scanned
                StartServers(PipeName, engine, stop, log);

                engine.Open();

                engine.Run(stop);
                engine.Release();
                log.Write("TrapShack Fan Control stopped");
            }

            return 0;
        }

        //--------------------------------------------------------------------//
        // Local pipe: one JSON request in, one JSON reply out. Signed-in     //
        // users on this PC may connect; nothing from the network.            //
        //--------------------------------------------------------------------//
        static void StartServers(string name, FanEngine engine, ManualResetEvent stop, Log log)
        {
            // Two, so the service's "shutdown" gets in while the app is being answered
            for(int i = 0; i < 2; i++)
            {
                new Thread(() => Serve(name, engine, stop, log)) { IsBackground = true, Name = "App pipe" }.Start();
            }
        }

        static void Serve(string name, FanEngine engine, ManualResetEvent stop, Log log)
        {
            var security = new PipeSecurity();
            // Whoever runs the engine (SYSTEM, or the self-test's user) opens the next instance
            security.AddAccessRule(new PipeAccessRule(WindowsIdentity.GetCurrent().User, PipeAccessRights.FullControl, AccessControlType.Allow));
            security.AddAccessRule(new PipeAccessRule(new SecurityIdentifier(WellKnownSidType.LocalSystemSid, null), PipeAccessRights.FullControl, AccessControlType.Allow));
            security.AddAccessRule(new PipeAccessRule(new SecurityIdentifier(WellKnownSidType.BuiltinAdministratorsSid, null), PipeAccessRights.FullControl, AccessControlType.Allow));
            security.AddAccessRule(new PipeAccessRule(new SecurityIdentifier(WellKnownSidType.InteractiveSid, null), PipeAccessRights.ReadWrite | PipeAccessRights.Synchronize, AccessControlType.Allow));
            security.AddAccessRule(new PipeAccessRule(new SecurityIdentifier(WellKnownSidType.NetworkSid, null), PipeAccessRights.FullControl, AccessControlType.Deny));

            while(!stop.WaitOne(0))
            {
                try
                {
                    using(var pipe = new NamedPipeServerStream(name, PipeDirection.InOut, 4, PipeTransmissionMode.Message,
                                                               PipeOptions.Asynchronous, 64 * 1024, 256 * 1024, security))
                    {
                        pipe.WaitForConnection();

                        // A program that connects and goes silent is cut off
                        Task exchange = Task.Run(() => Answer(pipe, engine, stop));

                        if(!exchange.Wait(ExchangeLimitMs))
                        {
                            pipe.Disconnect();
                            exchange.ContinueWith(t => t.Exception, TaskContinuationOptions.OnlyOnFaulted);
                        }
                    }
                }
                catch(AggregateException)
                {
                    // The other program left half way: its business
                }
                catch(Exception e)
                {
                    log.Write("Pipe: " + e.Message);
                    Thread.Sleep(200);
                }
            }
        }

        //--------------------------------------------------------------------//
        // Self-test: two programs connect and go silent; another must        //
        // still get its answer                                               //
        //--------------------------------------------------------------------//
        public static bool SelfTestPipe(FanEngine engine, Log log)
        {
            string name   = "TrapShackFansSelfTest-" + Guid.NewGuid().ToString("N");
            var    stop   = new ManualResetEvent(false);
            StartServers(name, engine, stop, log);

            var ask = Task.Run(() =>
            {
                using(var silent  = new NamedPipeClientStream(".", name, PipeDirection.InOut))
                using(var silent2 = new NamedPipeClientStream(".", name, PipeDirection.InOut))
                using(var client = new NamedPipeClientStream(".", name, PipeDirection.InOut))
                {
                    silent.Connect(2000);
                    silent2.Connect(2000);
                    client.Connect(5000);
                    client.ReadMode = PipeTransmissionMode.Message;

                    byte[] request = Encoding.UTF8.GetBytes("{\"cmd\":\"shutdown\"}");
                    client.Write(request, 0, request.Length);

                    return client.ReadByte() == '{' && stop.WaitOne(0);
                }
            });

            try { return ask.Wait(8000) && ask.Result; }
            catch(AggregateException e) { Console.WriteLine(e.InnerException); return false; }
        }

        static void Answer(NamedPipeServerStream pipe, FanEngine engine, ManualResetEvent stop)
        {
            string request = ReadMessage(pipe);
            byte[] bytes   = Encoding.UTF8.GetBytes(Handle(engine, request, stop));

            pipe.Write(bytes, 0, bytes.Length);
            pipe.Flush();
            pipe.WaitForPipeDrain();
        }

        static string ReadMessage(NamedPipeServerStream pipe)
        {
            var    buffer = new byte[8192];
            var    data   = new MemoryStream();

            do
            {
                int read = pipe.Read(buffer, 0, buffer.Length);
                if(read <= 0) break;
                data.Write(buffer, 0, read);
            }
            while(!pipe.IsMessageComplete && data.Length < 1024 * 1024);

            return Encoding.UTF8.GetString(data.ToArray());
        }

        static string Handle(FanEngine engine, string request, ManualResetEvent stop)
        {
            try
            {
                if(!(JsonNode.Parse(request) is JsonObject command) || !(command["cmd"] is JsonValue cmdValue) || !cmdValue.TryGetValue(out string cmd))
                {
                    return "{\"ok\":false,\"error\":\"bad request\"}";
                }

                switch(cmd)
                {
                    case "status":
                        return engine.Status().ToJsonString();

                    case "sensors":
                        return engine.AllSensors(command["restart"] is JsonValue again && again.TryGetValue(out bool restart) && restart).ToJsonString();

                    case "history":
                        return engine.History();

                    case "set":
                        engine.Apply(command);
                        return engine.Status().ToJsonString();

                    case "identify":
                        if(command["id"] is JsonValue id && id.TryGetValue(out string fanId)) engine.Identify(fanId);
                        return "{\"ok\":true}";

                    case "find_quiet":
                        if(command["id"] is JsonValue part && part.TryGetValue(out string partId) && command["do"] is JsonValue step && step.TryGetValue(out string what))
                        {
                            engine.FindQuiet(partId, what);
                        }
                        return engine.Status().ToJsonString();

                    case "shutdown":
                        stop.Set();
                        return "{\"ok\":true}";

                    default:
                        return "{\"ok\":false,\"error\":\"unknown command\"}";
                }
            }
            catch(Exception e)
            {
                return new JsonObject { ["ok"] = false, ["error"] = e.Message }.ToJsonString();
            }
        }
    }

    //------------------------------------------------------------------------//
    // Small rolling log next to the settings                                  //
    //------------------------------------------------------------------------//
    sealed class Log
    {
        readonly string path;
        readonly object sync = new object();

        const long Longest = 512 * 1024;

        public Log(string path)
        {
            this.path = path;
        }

        public void Write(string text)
        {
            lock(sync)
            {
                // Looked at every time: the engine can run for months
                try
                {
                    if(File.Exists(path) && new FileInfo(path).Length > Longest)
                    {
                        File.Copy(path, path + ".old", true);
                        File.Delete(path);
                    }
                }
                catch { }

                try { File.AppendAllText(path, DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss") + "  " + text + Environment.NewLine); }
                catch { }
            }
        }
    }
}
