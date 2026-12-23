// TrapShack Fan Control engine: sensors, presets, curves and the safety rules.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
//
// Safety, in order:
//  1. CPU at 95 C or GPU at 88 C or hotter: every fan we control goes to 100 %.
//  2. A temperature we can't read: that fan goes back to the BIOS.
//  3. Never below the fan's floor (20 %, pumps 50 %) unless set to BIOS control.
//  4. On exit, crash, or the service going away: every fan goes back to the BIOS.

using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json.Nodes;
using System.Threading;
using LibreHardwareMonitor.Hardware;

namespace TrapShackFans
{
    sealed class FanSettings
    {
        public string Name;                         // user's name, null = automatic
        public string Mode = "preset";              // preset | fixed | curve | auto
        public string Own  = null;                  // fixed | curve while a preset borrows the fan
        public string Source = null;                // cpu | gpu | max, null = automatic
        public double Fixed = 50;
        public string Preset = null;                // quiet | balanced | performance for this one alone, null = the one for all
        public List<double[]> Curve = null;         // [[temp, percent], ...]

        // Learned from the fan itself as it runs (kept between restarts)
        public double MaxRpm     = 0;               // RPM at full speed
        public double MinRpm     = 0;               // RPM at its lowest safe speed
        public double StallFloor = 0;               // raised if it ever stopped spinning
    }

    sealed class Fan
    {
        public string   Id;
        public IControl Control;            // LibreHardwareMonitor fans (motherboard, GPU, USB controllers)
        public bool     External;           // fans the TrapShack service drives (Lian Li wireless)
        public double   ExternalRpm = -1, ExternalPercent = -1, ExternalMin;
        public bool     ExternalPump;
        public bool     OfCooler;           // the pump or a fan of an AIO
        public bool     OwnSwitch;          // the user switched its device on itself: runs with fan control off too
        public ISensor  ControlSensor;
        public ISensor  Rpm;
        public string   HardwareName;
        public string   AutoName;
        public bool     IsGpu;
        public double   Applied = -1;
        public int      Sent    = -1;               // last whole percent the hardware was given
        public double   Target  = -1;
        public bool     Software;
        public DateTime IdentifyUntil = DateTime.MinValue;

        // Per tick
        public double   Planned = double.NaN;       // speed wanted this tick, NaN = BIOS
        public bool     Instant;                    // skip ramping (safety, finding, RPM sync)
        public double   SmoothRpm = double.NaN;
        public double   EstimatedMax = double.NaN;  // until a real full-speed reading exists
        public double   StableSeconds, StallSeconds;
        public double   LastApplied = -1;
        public bool     EverSpun;

        // RPM sync
        public double   SyncPercent = double.NaN;
        public double   SyncTargetRpm = double.NaN;
        public bool     SyncLeader;                 // runs at the plain preset speed; the others match it
        public double   SyncLagSeconds;             // at its preset speed and still slower than the leader

        public void ClearSync()
        {
            SyncPercent    = double.NaN;
            SyncTargetRpm  = double.NaN;
            SyncLeader     = false;
            SyncLagSeconds = 0;
        }
    }

    sealed class FanEngine
    {
        public const double CpuCritical = 95.0;
        public const double GpuCritical = 88.0;
        const int FailedTicksAllowed  = 3;      // then the fans go back to the BIOS
        const int StallSecondsAllowed = 30;     // a tick this long means a driver hung
        const string NoCpuTemperature = "The CPU temperature can't be read, so fans that depend on it are on automatic. "
                                      + "Installing the PawnIO driver (Settings in TrapShack RGB) usually fixes this.";
        const string NoGpuTemperature = "The graphics card temperature can't be read, so fans set to follow it are on automatic. "
                                      + "Set them to follow the CPU or the hotter of the two, or check the graphics driver.";
        const double HoldBand = 2.0;    // % : smaller drops than this are ignored

        // How fast fans speed up and slow down (% per second), per preset.
        // Up is quick enough to stay ahead of heat; down is slow so the
        // change in sound is never noticed and fans don't hunt
        double StepUp(Fan fan)
        {
            if(IsPump(fan, SettingsFor(fan))) return PumpStepUp;
            string key = PresetOf(fan);
            return key == "quiet" ? 5.0 : key == "performance" ? 15.0 : 8.0;
        }

        double StepDown(Fan fan)
        {
            if(IsPump(fan, SettingsFor(fan))) return PumpStepDown;
            string key = PresetOf(fan);
            return key == "quiet" ? 1.5 : key == "performance" ? 3.0 : 2.0;
        }

        // Cooling has to pass this many degrees before fans slow down, so a
        // temperature sitting right on a step of the curve can't make them
        // go up and down
        double Hysteresis { get { return preset == "quiet" ? 3.0 : preset == "performance" ? 1.5 : 2.0; } }

        //--------------------------------------------------------------------//
        // Presets, tuned for today's CPUs and graphics cards. CPUs (Ryzen    //
        // Tctl, Intel package) idle around 40-50 C and game at 65-80 C;      //
        // graphics cores idle around 35-45 C and game at 60-78 C.            //
        //--------------------------------------------------------------------//
        static readonly Dictionary<string, double[][]> CpuPresets = new Dictionary<string, double[][]>
        {
            { "quiet",       new[] { new[] { 40.0, 25.0 }, new[] { 60.0, 30.0 }, new[] { 70.0, 40.0 }, new[] { 80.0, 60.0 }, new[] { 90.0, 100.0 } } },
            { "balanced",    new[] { new[] { 40.0, 30.0 }, new[] { 55.0, 40.0 }, new[] { 70.0, 55.0 }, new[] { 80.0, 75.0 }, new[] { 90.0, 100.0 } } },
            { "performance", new[] { new[] { 40.0, 40.0 }, new[] { 55.0, 55.0 }, new[] { 70.0, 75.0 }, new[] { 80.0, 90.0 }, new[] { 85.0, 100.0 } } },
        };

        static readonly Dictionary<string, double[][]> GpuPresets = new Dictionary<string, double[][]>
        {
            { "quiet",       new[] { new[] { 45.0, 25.0 }, new[] { 60.0, 30.0 }, new[] { 70.0, 45.0 }, new[] { 78.0, 65.0 }, new[] { 85.0, 100.0 } } },
            { "balanced",    new[] { new[] { 45.0, 30.0 }, new[] { 60.0, 40.0 }, new[] { 70.0, 60.0 }, new[] { 78.0, 80.0 }, new[] { 85.0, 100.0 } } },
            { "performance", new[] { new[] { 40.0, 40.0 }, new[] { 55.0, 55.0 }, new[] { 65.0, 75.0 }, new[] { 75.0, 100.0 } } },
        };

        // An AIO's liquid moves slowly and sits far below the CPU: 30 degrees is
        // idle, the low 40s are a long gaming session on most coolers
        static readonly Dictionary<string, double[][]> LiquidPresets = new Dictionary<string, double[][]>
        {
            { "quiet",       new[] { new[] { 30.0, 25.0 }, new[] { 35.0, 35.0 }, new[] { 39.0, 55.0 }, new[] { 43.0, 100.0 } } },
            { "balanced",    new[] { new[] { 29.0, 30.0 }, new[] { 34.0, 45.0 }, new[] { 38.0, 70.0 }, new[] { 42.0, 100.0 } } },
            { "performance", new[] { new[] { 28.0, 40.0 }, new[] { 32.0, 60.0 }, new[] { 36.0, 85.0 }, new[] { 40.0, 100.0 } } },
        };

        // Pumps. What wears one out is heat, running dry and changing speed all
        // day, so each preset is one steady speed: enough flow for any load,
        // and well short of full, which cools no better and only adds noise
        // and wear. More flow comes in steps once the liquid is warm or the
        // CPU is close to its limit, and every change is a slow one
        static readonly Dictionary<string, double> PumpLevels = new Dictionary<string, double>
        {
            { "quiet", 50.0 }, { "balanced", 60.0 }, { "performance", 75.0 },
        };
        const double PumpStepUp       = 3.0;    // % a second
        const double PumpStepDown     = 1.0;
        const double PumpLevelStep    = 5.0;    // % : between two speeds above the preset's
        const double LiquidHysteresis = 1.0;    // degrees, and the liquid has no spikes to smooth

        static bool IsPreset(string name) { return CpuPresets.ContainsKey(name); }

        bool syncRpm;
        bool dirty;
        double testSeconds;     // self-test: simulated tick length
        DateTime lastSave = DateTime.MinValue;
        DateTime lastTick = DateTime.MinValue;

        readonly object      sync = new object();
        readonly string      configPath;
        readonly Log         log;
        readonly Computer    computer;

        // USB fan controllers LibreHardwareMonitor knows (NZXT Kraken/Grid, Aqua Computer,
        // Razer PWM hub, ...): scanned on their own, in the background and with a time
        // limit, so one slow USB device can never hold up the motherboard and GPU fans.
        // Lian Li and Corsair come through the TrapShack service instead.
        readonly Computer    controllers = new Computer { IsControllerEnabled = true };
        volatile bool        controllersOpened;

        // Service calls are made outside the lock, after each tick
        readonly List<KeyValuePair<string, int>> pendingSets     = new List<KeyValuePair<string, int>>();
        readonly List<string>                    pendingReleases = new List<string>();
        readonly List<Fan>   fans = new List<Fan>();
        readonly UpdateVisitor visitor = new UpdateVisitor();
        readonly ServiceBridge bridge  = new ServiceBridge();

        // First run: the BIOS keeps the fans until a preset is picked
        bool    enabled = false;
        string  preset  = "balanced";
        Dictionary<string, FanSettings> settings = new Dictionary<string, FanSettings>();

        double  cpuLoad = double.NaN, gpuLoad = double.NaN;          // only shown, never steered by
        double  cpuTemp = double.NaN, gpuTemp = double.NaN;          // as measured: safety uses these
        double  cpuControl = double.NaN, gpuControl = double.NaN;    // spike-free: fan curves use these
        double  liquidTemp = double.NaN, liquidControl = double.NaN; // an AIO's liquid, from the service
        double  clock;                                               // seconds of control time
        readonly Queue<KeyValuePair<double, double>> cpuWindow = new Queue<KeyValuePair<double, double>>();
        readonly Queue<KeyValuePair<double, double>> gpuWindow = new Queue<KeyValuePair<double, double>>();
        readonly Queue<KeyValuePair<double, double>> liquidWindow = new Queue<KeyValuePair<double, double>>();
        DateTime lastWall = DateTime.MinValue;
        string  cpuName = "", gpuName = "";
        bool    released;
        bool    opened;
        int     failedTicks;
        long    ticksDone;
        string  error = "";

        // Where the CPU and graphics card temperatures come from (the self-test feeds its own)
        Func<KeyValuePair<double, double>> readTemperatures;

        public FanEngine(string configPath, Log log)
        {
            this.configPath  = configPath;
            this.log         = log;
            readTemperatures = ReadTemperatures;

            computer = new Computer
            {
                IsCpuEnabled         = true,
                IsGpuEnabled         = true,
                IsMotherboardEnabled = true,
                // USB fan controllers are scanned separately (see OpenControllers)
                IsControllerEnabled  = false,
                IsMemoryEnabled      = false,
                IsStorageEnabled     = false,
                IsNetworkEnabled     = false,
            };

            LoadConfig();
        }

        //--------------------------------------------------------------------//
        // Start-up                                                           //
        //--------------------------------------------------------------------//
        public void Open()
        {
            try
            {
                computer.Open();
                computer.Accept(visitor);
                opened = true;
            }
            catch(Exception e)
            {
                error = "Could not read the hardware sensors: " + e.Message;
                log.Write(error);
                return;
            }

            lock(sync)
            {
                AddFans(computer);

                log.Write($"Found {fans.Count} controllable fan(s): " + string.Join(", ", fans.Select(f => f.HardwareName + " / " + f.AutoName)));

                if(fans.Count == 0 && string.IsNullOrEmpty(error))
                {
                    error = "No controllable fans found. Motherboard fans need the PawnIO driver (Settings in TrapShack RGB can install it).";
                }
            }

            OpenControllers();
        }

        void OpenControllers()
        {
            var scan = new Thread(() =>
            {
                try
                {
                    controllers.Open();
                    controllers.Accept(visitor);

                    bool none;
                    lock(sync)
                    {
                        int before = fans.Count;
                        AddFans(controllers);
                        none = fans.Count == before;
                        controllersOpened = !none;

                        if(!none)
                        {
                            log.Write($"Found {fans.Count - before} fan(s) on USB controllers");
                            if(error.StartsWith("No controllable fans")) error = "";
                        }
                    }

                    // Nothing there: stop updating it. It is NOT closed: closing a
                    // LibreHardwareMonitor Computer also closes the shared low-level
                    // driver, and CPU and GPU temperatures stop reading
                    if(none)
                    {
                        Memory.Trim();
                    }
                }
                catch(Exception e)
                {
                    log.Write("USB fan controllers skipped: " + e.Message);
                }
            }) { IsBackground = true, Name = "USB fan controllers" };

            // Motherboard and GPU fans don't wait for it; if a device hangs
            // the scan, everything else keeps working without it
            scan.Start();
        }

        void AddFans(Computer source)
        {
            foreach(IHardware top in source.Hardware)
            foreach(IHardware hardware in new[] { top }.Concat(top.SubHardware))
            {
                foreach(ISensor sensor in hardware.Sensors)
                {
                    if(sensor.SensorType != SensorType.Control || sensor.Control == null)
                    {
                        continue;
                    }

                    ISensor rpm = hardware.Sensors.FirstOrDefault(x => x.SensorType == SensorType.Fan && x.Index == sensor.Index)
                               ?? hardware.Sensors.FirstOrDefault(x => x.SensorType == SensorType.Fan && x.Name == sensor.Name.Replace(" Control", ""));

                    bool isGpu = IsGpu(hardware.HardwareType) || IsGpu(top.HardwareType);

                    fans.Add(new Fan
                    {
                        Id            = sensor.Control.Identifier.ToString(),
                        Control       = sensor.Control,
                        ControlSensor = sensor,
                        Rpm           = rpm,
                        HardwareName  = hardware.Name,
                        AutoName      = rpm != null ? rpm.Name : sensor.Name.Replace(" Control", ""),
                        IsGpu         = isGpu,
                    });
                }
            }
        }

        static bool IsGpu(HardwareType type)
        {
            return type == HardwareType.GpuNvidia || type == HardwareType.GpuAmd || type == HardwareType.GpuIntel;
        }

        IEnumerable<IHardware> AllHardware()
        {
            foreach(IHardware hardware in computer.Hardware)
            {
                yield return hardware;

                foreach(IHardware sub in hardware.SubHardware)
                {
                    yield return sub;
                }
            }
        }

        //--------------------------------------------------------------------//
        // Main loop: once a second                                           //
        //--------------------------------------------------------------------//
        //--------------------------------------------------------------------//
        // Light by design: every second while the app is watching, temps     //
        // are climbing or fans are still ramping; every two seconds when     //
        // everything has settled. Start-up memory is handed back too.        //
        //--------------------------------------------------------------------//
        public void Run(WaitHandle stop)
        {
            new Thread(WatchForHang) { IsBackground = true, Name = "Hang watch" }.Start();

            int      interval = 1000;
            DateTime nextTrim = DateTime.UtcNow.AddSeconds(20);

            while(!stop.WaitOne(interval))
            {
                TryTick();
                Interlocked.Increment(ref ticksDone);

                interval = Busy() ? 1000 : 2000;

                if(DateTime.UtcNow >= nextTrim)
                {
                    Memory.Trim();
                    nextTrim = DateTime.UtcNow.AddMinutes(5);
                }
            }
        }

        DateTime lastWatched = DateTime.MinValue;
        double   lastCpu = double.NaN, lastGpu = double.NaN;

        bool Busy()
        {
            lock(sync)
            {
                bool watched  = (DateTime.UtcNow - lastWatched).TotalSeconds < 5;
                bool rising   = (!double.IsNaN(cpuTemp) && !double.IsNaN(lastCpu) && cpuTemp - lastCpu > 0.8)
                             || (!double.IsNaN(gpuTemp) && !double.IsNaN(lastGpu) && gpuTemp - lastGpu > 0.8);
                bool ramping  = fans.Any(f => f.Software && f.Target >= 0 && Math.Abs(f.Applied - f.Target) >= 1.0);
                bool finding  = fans.Any(f => f.IdentifyUntil > DateTime.UtcNow);
                bool critical = (!double.IsNaN(cpuTemp) && cpuTemp >= CpuCritical - 10) || (!double.IsNaN(gpuTemp) && gpuTemp >= GpuCritical - 10);

                lastCpu = cpuTemp;
                lastGpu = gpuTemp;

                return watched || rising || ramping || finding || critical;
            }
        }

        void TryTick()
        {
            try
            {
                Tick();
                failedTicks = 0;
            }
            catch(Exception e)
            {
                failedTicks++;

                // The first is worth the details; the same thing every second is not
                if(failedTicks == 1)
                {
                    log.Write("Tick failed: " + e);
                }

                // Driving fans blind is worse than not driving them
                if(failedTicks == FailedTicksAllowed)
                {
                    log.Write("The sensors keep failing: fans handed back to the BIOS until they work");
                    HandBackAll();
                }
            }
        }

        void HandBackAll()
        {
            List<string> releases;

            lock(sync)
            {
                foreach(Fan fan in fans)
                {
                    try
                    {
                        HandBack(fan);
                    }
                    catch(Exception e)
                    {
                        log.Write($"{fan.AutoName}: {e.Message}");
                    }
                }

                releases = new List<string>(pendingReleases);
                pendingSets.Clear();
                pendingReleases.Clear();
            }

            foreach(string id in releases)
            {
                bridge.Release(id);
            }
        }

        //--------------------------------------------------------------------//
        // A sensor driver can hang a tick for good, and fans would stay at   //
        // their last speed. This hands them back, then ends the engine; the  //
        // service starts a fresh one.                                        //
        //--------------------------------------------------------------------//
        void WatchForHang()
        {
            var watch = new StallWatch(StallSecondsAllowed);

            while(!watch.Stalled(Interlocked.Read(ref ticksDone)))
            {
                Thread.Sleep(1000);
            }

            log.Write("The sensors stopped responding: handing the fans back and starting again");

            // Handing back goes through the same driver, so it may hang too
            var release = new Thread(Release) { IsBackground = true };
            release.Start();
            release.Join(5000);

            System.Diagnostics.Process.GetCurrentProcess().Kill();
        }

        void Tick()
        {
            if(!opened)
            {
                return;
            }

            // Hardware and service reads happen outside the lock, so the app
            // always gets an answer straight away
            KeyValuePair<double, double> temperatures = readTemperatures();
            JsonArray                    external     = bridge.List();   // null: no answer, so nothing is sent to it this tick

            // A long gap between ticks means the PC slept. The motherboard
            // hands its fans back to the BIOS on wake, so take every fan back
            DateTime wall    = DateTime.UtcNow;
            bool     resumed = lastWall != DateTime.MinValue && (wall - lastWall).TotalSeconds > 20;
            lastWall = wall;

            List<KeyValuePair<string, int>> sets;
            List<string>                    releases;

            lock(sync)
            {
                if(released)
                {
                    return;
                }

                cpuTemp = temperatures.Key;
                gpuTemp = temperatures.Value;

                if(resumed)
                {
                    Resumed();
                }

                if(external != null)
                {
                    RefreshExternal(external);
                }
                else
                {
                    liquidTemp = double.NaN;    // never steer by an old reading
                }

                Step();

                sets     = new List<KeyValuePair<string, int>>(pendingSets);
                releases = new List<string>(pendingReleases);
                pendingSets.Clear();
                pendingReleases.Clear();
            }

            // One that stopped answering never holds up the motherboard's fans
            bool answering = external != null;

            foreach(KeyValuePair<string, int> set in sets)
            {
                answering = answering && bridge.Set(set.Key, set.Value);
            }

            foreach(string id in releases)
            {
                answering = answering && bridge.Release(id);
            }
        }

        //--------------------------------------------------------------------//
        // After sleep: forget what we think each fan is set to, so the next  //
        // step writes every fan again, and start the smoothing afresh.       //
        // Caller holds sync.                                                 //
        //--------------------------------------------------------------------//
        void Resumed()
        {
            log.Write("Woke from sleep: taking the fans back");

            foreach(Fan fan in fans)
            {
                fan.Software      = false;
                fan.Applied       = -1;
                fan.StableSeconds = 0;
                fan.StallSeconds  = 0;
                fan.LastApplied   = -1;
                fan.SmoothRpm     = double.NaN;
                fan.ClearSync();
            }

            cpuWindow.Clear();
            gpuWindow.Clear();
            liquidWindow.Clear();
            cpuControl    = double.NaN;
            gpuControl    = double.NaN;
            liquidControl = double.NaN;
            lastTick   = DateTime.MinValue;
        }

        //--------------------------------------------------------------------//
        // One control step on the current temperatures. Caller holds sync.   //
        //--------------------------------------------------------------------//
        void Step()
        {
            // Ramps are per second, whatever the tick length
            DateTime now = DateTime.UtcNow;
            double   dt  = testSeconds > 0 ? testSeconds
                         : (lastTick == DateTime.MinValue) ? 1.0 : Math.Max(0.2, Math.Min(5.0, (now - lastTick).TotalSeconds));
            lastTick = now;
            clock   += dt;

            cpuControl    = Settle(cpuWindow, cpuControl, cpuTemp, dt, Hysteresis);
            gpuControl    = Settle(gpuWindow, gpuControl, gpuTemp, dt, Hysteresis);
            liquidControl = Settle(liquidWindow, liquidControl, liquidTemp, dt, LiquidHysteresis);

            bool critical = (!double.IsNaN(cpuTemp) && cpuTemp >= CpuCritical) || (!double.IsNaN(gpuTemp) && gpuTemp >= GpuCritical);

            foreach(Fan fan in fans)
            {
                try
                {
                    Learn(fan, dt);
                    fan.Instant = critical;
                    fan.Planned = Plan(fan, critical);
                }
                catch(Exception e)
                {
                    log.Write($"{fan.AutoName}: {e.Message}");
                    fan.Planned = double.NaN;
                }
            }

            if(syncRpm && enabled && !critical && preset != "full")
            {
                SyncRpm(dt);
            }
            else
            {
                foreach(Fan fan in fans) { fan.ClearSync(); }
            }

            foreach(Fan fan in fans)
            {
                try
                {
                    if(double.IsNaN(fan.Planned)) HandBack(fan);
                    else                          Write(fan, fan.Planned, fan.Instant, dt);
                }
                catch(Exception e)
                {
                    log.Write($"{fan.AutoName}: {e.Message}");
                }
            }

            if(dirty && (now - lastSave).TotalSeconds > 60)
            {
                SaveConfig();
            }
        }


        //--------------------------------------------------------------------//
        // Self-test (TrapShackFans.exe --self-test): the real control logic  //
        // on simulated fans, no hardware or service needed. Run by CI.       //
        //--------------------------------------------------------------------//
        sealed class SimFan
        {
            public Fan    Fan;
            public double Max, Gamma, Stall, Offset = 0.2;

            public double Rpm()
            {
                double applied = Fan.Applied;
                if(applied < 0)     return Max * 0.5;           // BIOS speed
                if(applied < Stall) return 0;
                return Max * (Offset + (1.0 - Offset) * Math.Pow(applied / 100.0, Gamma));
            }
        }

        sealed class SimControl : IControl
        {
            public double Percent = -1;

            public ControlMode ControlMode   { get; private set; }
            public Identifier  Identifier    { get { return new Identifier("sim"); } }
            public float       MaxSoftwareValue { get { return 100; } }
            public float       MinSoftwareValue { get { return 0; } }
            public ISensor     Sensor        { get { return null; } }
            public float       SoftwareValue { get { return (float)Percent; } }

            public void SetDefault()           { Percent = -1;    ControlMode = ControlMode.Default; }
            public void SetSoftware(float value) { Percent = value; ControlMode = ControlMode.Software; }
        }

        public static int SelfTest(Log log)
        {
            int failures = 0;
            Action<bool, string> check = (ok, what) =>
            {
                Console.WriteLine((ok ? "PASS " : "FAIL ") + what);
                if(!ok) failures++;
            };

            // A fresh file every run: the engine also reads a .bak copy when the
            // main file is missing, so a fixed name picks up the last run's settings
            string config = Path.Combine(Path.GetTempPath(), "trapshack-fans-selftest-" + Guid.NewGuid().ToString("N") + ".json");
            Action cleanup = () =>
            {
                foreach(string leftover in new[] { config, config + ".bak", config + ".tmp" })
                {
                    try { if(File.Exists(leftover)) File.Delete(leftover); } catch { }
                }

                // Older builds used one fixed name: clear those out too
                foreach(string old in new[] { "", ".bak", ".tmp" })
                {
                    try { File.Delete(Path.Combine(Path.GetTempPath(), "trapshack-fans-selftest.json" + old)); } catch { }
                }
            };
            cleanup();

            var engine = new FanEngine(config, log);
            engine.bridge.Offline = true;
            engine.opened         = true;
            engine.testSeconds    = 1.0;

            var sims = new List<SimFan>();
            Func<string, string, double, double, double, bool, SimFan> add = (id, name, max, gamma, stall, pump) =>
            {
                var fan = new Fan { Id = id, External = true, HardwareName = "Simulated", AutoName = name, ExternalPump = pump };
                engine.fans.Add(fan);
                var sim = new SimFan { Fan = fan, Max = max, Gamma = gamma, Stall = stall };
                sims.Add(sim);
                return sim;
            };

            SimFan a    = add("a", "System Fan 1", 1600, 0.9, 0,  false);
            SimFan b    = add("b", "System Fan 2", 1500, 1.0, 0,  false);
            SimFan c    = add("c", "System Fan 3", 1400, 1.3, 0,  false);
            SimFan cpu  = add("cpu", "CPU Fan",    1800, 1.0, 0,  false);
            SimFan pump = add("p", "AIO Pump",     3000, 1.0, 0,  true);
            SimFan st   = add("s", "System Fan 4", 1400, 1.0, 30, false);
            SimFan gpu  = add("g", "GPU Fan 1",    3000, 1.0, 0,  false);
            gpu.Fan.IsGpu = true;
            var    others = sims.Where(x => x != gpu).ToList();

            Action<int, double, double> run = (steps, cpuT, gpuT) =>
            {
                for(int i = 0; i < steps; i++)
                {
                    foreach(SimFan sim in sims) sim.Fan.ExternalRpm = sim.Rpm();
                    lock(engine.sync)
                    {
                        engine.cpuTemp = cpuT;
                        engine.gpuTemp = gpuT;
                        engine.Step();
                        engine.pendingSets.Clear();
                        engine.pendingReleases.Clear();
                    }
                }
            };

            Func<string, JsonObject> cmd = text => JsonNode.Parse(text) as JsonObject;

            // First run: BIOS keeps control until a preset is picked
            run(3, 50, 40);
            check(a.Fan.Applied < 0 && !a.Fan.Software, "first run leaves fans to the BIOS");

            // Quiet, cool PC
            engine.Apply(cmd("{\"preset\":\"quiet\"}"));
            run(30, 50, 40);
            check(Math.Abs(a.Fan.Applied - 27.5) < 1.5, $"quiet, CPU 50 C: case fans near 27.5% (got {a.Fan.Applied:0.0})");
            check(Math.Abs(pump.Fan.Applied - 50) < 0.5, $"pump steady at 50% on quiet (got {pump.Fan.Applied:0.0})");
            check(st.Fan.Applied >= 30 && st.Rpm() > 0, $"a fan that stalls below 30% learns a higher minimum (got {st.Fan.Applied:0.0}%)");

            // Noise smoothing: a short CPU spike (a game or app opening) is ignored...
            double calm = a.Fan.Applied;
            run(3, 85, 40);
            check(a.Fan.Applied - calm < 1.0, $"a 3 second CPU spike doesn't rev the fans ({calm:0.0}% -> {a.Fan.Applied:0.0}%)");
            run(5, 50, 40);
            check(Math.Abs(a.Fan.Applied - calm) < 1.0, $"fans stay put after the spike (got {a.Fan.Applied:0.0}%)");

            // ...but real, lasting heat is followed
            run(30, 80, 40);
            check(a.Fan.Applied > 50, $"lasting heat is followed (got {a.Fan.Applied:0.0}%)");
            run(30, 50, 40);

            // Gaming: hot graphics card, cool CPU
            run(30, 45, 80);
            check(a.Fan.Applied > 70, $"case fans follow the hot graphics card (got {a.Fan.Applied:0.0})");
            check(cpu.Fan.Applied < 35, $"the CPU cooler follows the CPU only (got {cpu.Fan.Applied:0.0})");

            // Fans slow down gently, never in a jump
            double before = a.Fan.Applied;
            run(1, 45, 40);
            check(before - a.Fan.Applied <= 2.01 && a.Fan.Applied < before, "slows down at no more than 2% a second");

            // A temperature wobbling around a step of the curve doesn't make fans hunt
            engine.Apply(cmd("{\"preset\":\"balanced\"}"));
            run(60, 70, 40);
            double low = double.MaxValue, high = double.MinValue;
            for(int i = 0; i < 60; i++)
            {
                run(1, (i % 4 < 2) ? 71.5 : 68.5, 40);
                low  = Math.Min(low,  a.Fan.Applied);
                high = Math.Max(high, a.Fan.Applied);
            }
            check(high - low < 1.5, $"a temperature wobbling by 3 C keeps fans steady ({low:0.0}-{high:0.0}%)");

            // Performance reacts quickly to lasting heat
            engine.Apply(cmd("{\"preset\":\"performance\"}"));
            run(30, 50, 40);
            double cool = a.Fan.Applied;
            run(8, 80, 40);
            check(a.Fan.Applied - cool > 20, $"performance ramps up quickly under load ({cool:0.0}% -> {a.Fan.Applied:0.0}%)");

            // RPM sync, switched on straight from Balanced with no full-speed
            // run first, so top speeds are unknown (this is how people use it)
            engine.Apply(cmd("{\"preset\":\"balanced\"}"));
            run(60, 60, 40);
            var plain = sims.ToDictionary(x => x, x => x.Fan.Applied);
            engine.Apply(cmd("{\"sync_rpm\":true}"));
            run(120, 60, 40);
            var synced  = sims.Where(x => !double.IsNaN(x.Fan.SyncTargetRpm)).ToList();
            var matched = synced.Where(x => x.Fan.Applied > Floor(x.Fan, engine.SettingsFor(x.Fan)) + 0.5).ToList();
            check(sims.All(x => x.Fan.Applied <= plain[x] + 0.5), "match fan speeds never speeds a fan up: " + string.Join(" / ", sims.Select(x => $"{plain[x]:0}->{x.Fan.Applied:0}%")));
            check(sims.All(x => x.Fan.Applied < 90), "match fan speeds never sends fans to full");
            check(synced.Count >= 3 && matched.Count >= 2, $"case fans are in the matched group ({synced.Count} synced, {matched.Count} eased down)");
            double matchRpm = synced.Count > 0 ? synced[0].Fan.SyncTargetRpm : double.NaN;
            check(synced.All(x => x.Fan.Applied <= Floor(x.Fan, engine.SettingsFor(x.Fan)) + 0.5 || Math.Abs(x.Rpm() - x.Fan.SyncTargetRpm) <= Math.Max(25, x.Fan.SyncTargetRpm * 0.05)),
                  "matched fans spin together: " + string.Join(" / ", synced.Select(x => $"{x.Rpm():0}")) + $" RPM (target {matchRpm:0})");
            check(double.IsNaN(pump.Fan.SyncTargetRpm), "pumps are never speed-matched");

            // Safety
            run(1, 96, 40);
            check(others.All(x => Math.Abs(x.Fan.Applied - 100) < 0.01), "CPU past 95 C: every fan to 100% at once");
            check(gpu.Fan.Applied < 0 && !gpu.Fan.Software, "graphics card fans stay with the card, even when hot");

            engine.Apply(cmd("{\"preset\":\"full\"}"));
            run(1, 40, 40);
            check(others.All(x => Math.Abs(x.Fan.Applied - 100) < 0.01), "full speed preset");
            check(gpu.Fan.Applied < 0, "graphics card fans stay with the card on Full speed");
            engine.Apply(cmd("{\"preset\":\"performance\"}"));
            run(5, 70, 80);
            check(gpu.Fan.Applied < 0, "graphics card fans stay with the card on Performance");

            // Per-fan settings
            engine.Apply(cmd("{\"fan\":{\"id\":\"b\",\"mode\":\"fixed\",\"fixed\":40,\"name\":\"Front intake\"}}"));
            run(40, 60, 40);
            check(Math.Abs(b.Fan.Applied - 40) < 0.5, $"fixed speed (got {b.Fan.Applied:0.0})");
            engine.Apply(cmd("{\"fan\":{\"id\":\"b\",\"mode\":\"auto\"}}"));
            run(1, 60, 40);
            check(b.Fan.Applied < 0 && !b.Fan.Software, "a fan set to BIOS is handed back");

            // A preset borrows the fans; Custom gives each its own setting back
            engine.Apply(cmd("{\"fan\":{\"id\":\"c\",\"mode\":\"curve\",\"curve\":[[30,20],[80,90]]}}"));
            engine.Apply(cmd("{\"preset\":\"quiet\"}"));
            check(engine.settings["c"].Mode == "preset", "a preset puts a fan with its own curve on the preset");
            engine.Apply(cmd("{\"preset\":\"custom\"}"));
            check(engine.settings["c"].Mode == "curve" && engine.settings["c"].Curve != null, "Custom brings back a fan's own curve");
            engine.Apply(cmd("{\"preset\":\"balanced\"}"));
            lock(engine.sync) { engine.SaveConfig(); }
            var borrowed = new FanEngine(config, log);
            check(borrowed.settings["c"].Own == "curve", "a fan's own setting is remembered after a restart");
            engine.Apply(cmd("{\"fan\":{\"id\":\"c\",\"mode\":\"preset\"}}"));
            engine.Apply(cmd("{\"preset\":\"custom\"}"));

            // No graphics card reading: a fan following it is safe with the BIOS, and the page says why
            engine.Apply(cmd("{\"fan\":{\"id\":\"a\",\"source\":\"gpu\"}}"));
            run(3, 50, double.NaN);
            check(a.Fan.Applied < 0 && engine.Status().ToJsonString().Contains("graphics card temperature"),
                  "a fan following a graphics card with no reading goes to the BIOS, and says so");
            engine.Apply(cmd("{\"fan\":{\"id\":\"a\",\"source\":\"max\"}}"));
            run(3, 50, 40);
            check(!engine.Status().ToJsonString().Contains("graphics card temperature"), "the note goes once the reading is back");

            // Following the cooler's liquid: the service sends it with the cooler's fans
            lock(engine.sync)
            {
                var listed = new JsonArray();
                foreach(SimFan sim in sims) listed.Add(new JsonObject { ["id"] = sim.Fan.Id, ["name"] = sim.Fan.AutoName });
                listed.Add(new JsonObject { ["id"] = "aio:pump", ["name"] = "Pump", ["pump"] = true, ["liquid"] = 34.5 });
                engine.RefreshExternal(listed);
                engine.fans.RemoveAll(f => f.Id == "aio:pump");
            }
            check(engine.Status().ToJsonString().Contains("\"liquid\":34.5"), "the cooler's liquid temperature comes through from the service");
            engine.Apply(cmd("{\"preset\":\"balanced\"}"));
            engine.Apply(cmd("{\"fan\":{\"id\":\"a\",\"source\":\"liquid\"}}"));
            lock(engine.sync) { engine.liquidTemp = 30; }
            run(60, 50, 40);
            double coolLiquid = a.Fan.Applied;
            lock(engine.sync) { engine.liquidTemp = 40; }
            run(60, 50, 40);
            check(engine.Status().ToJsonString().Contains("\"source\":\"liquid\"") && a.Fan.Applied > coolLiquid + 15,
                  $"a fan following the liquid speeds up as it warms ({coolLiquid:0}% at 30\u00b0, {a.Fan.Applied:0}% at 40\u00b0)");
            lock(engine.sync) { engine.liquidTemp = double.NaN; }
            run(60, 50, 40);
            check(a.Fan.Software && a.Fan.Applied > 0, $"with no liquid reading it follows the CPU and graphics card instead (got {a.Fan.Applied:0}%)");

            // Your own curve drawn for the liquid (29-42 degrees): with no liquid reading the
            // CPU's 50 degrees must not be read on that scale, which would mean full speed
            engine.Apply(cmd("{\"preset\":\"custom\"}"));
            engine.Apply(cmd("{\"fan\":{\"id\":\"a\",\"mode\":\"curve\",\"source\":\"liquid\",\"curve\":[[29,30],[34,45],[38,70],[42,100]]}}"));
            run(60, 50, 40);
            check(a.Fan.Software && a.Fan.Applied > 0 && a.Fan.Applied < 80,
                  $"a liquid curve with no liquid reading falls back to the CPU and graphics card presets, not full speed (got {a.Fan.Applied:0}%)");

            // Following the CPU from here on: that curve was drawn for the liquid, and the
            // CPU's 50 degrees would be full speed on it
            engine.Apply(cmd("{\"fan\":{\"id\":\"a\",\"source\":\"cpu\"}}"));
            run(60, 50, 40);
            check(a.Fan.Software && a.Fan.Applied > 0 && a.Fan.Applied < 80,
                  $"a curve drawn for the liquid is never read for the CPU (got {a.Fan.Applied:0}%)");
            engine.Apply(cmd("{\"fan\":{\"id\":\"a\",\"mode\":\"preset\",\"source\":\"max\"}}"));

            // Identify: full speed at once so it can be spotted, then back to normal
            // (this fan was left with the motherboard above, so "normal" is the BIOS)
            double beforeIdentify = b.Fan.Applied;
            engine.Identify("b");
            run(1, 50, 40);
            check(b.Fan.Applied >= 99.9, $"Identify spins the fan to full at once (got {b.Fan.Applied:0}%)");
            lock(engine.sync) { b.Fan.IdentifyUntil = DateTime.MinValue; }
            run(60, 50, 40);
            check(b.Fan.Applied == beforeIdentify, $"after Identify the fan goes back to what it was doing ({beforeIdentify:0} -> {b.Fan.Applied:0})");

            // Status answers and survives JSON
            string status = engine.Status().ToJsonString();
            check(status.Contains("\"sync_rpm\":true") && status.Contains("Front intake"), "status reply");

            // Settings and learned data survive a restart
            lock(engine.sync) { engine.SaveConfig(); }
            var again = new FanEngine(config, log);
            check(again.syncRpm && again.preset == "custom" && again.enabled, "settings kept after a restart");
            check(again.settings.ContainsKey("s") && again.settings["s"].StallFloor >= 30, "learned minimums kept after a restart");

            // Waking from sleep: every fan is written again
            lock(engine.sync) { engine.Resumed(); }
            check(a.Fan.Applied < 0 && !a.Fan.Software, "after sleep the engine forgets the old fan settings");
            run(1, 60, 40);
            check(a.Fan.Software && a.Fan.Applied > 0, $"after sleep the fans are taken back (got {a.Fan.Applied:0.0}%)");

            // Motherboard fans: a slow change still reaches the fan, however small its steps
            var header = new SimControl();
            var board  = new Fan { Id = "board", Control = header, HardwareName = "Simulated", AutoName = "Motherboard fan" };
            lock(engine.sync)
            {
                for(double percent = 30; percent <= 60; percent += 0.3) engine.Write(board, percent, false, 1.0);
                check(header.Percent >= 59, $"a slow rise reaches a motherboard fan (got {header.Percent:0}%)");

                for(double percent = 60; percent <= 99.8; percent += 0.3) engine.Write(board, percent, false, 1.0);
                engine.Write(board, 100, true, 1.0);
                check(header.Percent == 100, $"the safety step reaches a motherboard fan already close to full (got {header.Percent:0}%)");

                engine.HandBack(board);
                engine.Write(board, 100, true, 1.0);
                check(header.Percent == 100, $"a fan taken back is written again (got {header.Percent:0}%)");
            }

            // Case fans cool the CPU too: without its temperature they go back to the BIOS
            engine.Apply(cmd("{\"preset\":\"balanced\"}"));
            run(1, double.NaN, 45);
            check(a.Fan.Applied < 0 && !a.Fan.Software, "case fans go back to the BIOS when the CPU temperature can't be read");
            check(engine.Status()["error"].ToString().Contains("CPU temperature"), "the app is told when the CPU temperature can't be read");
            run(1, 60, 45);
            check(a.Fan.Software, "case fans are taken back once the CPU temperature reads again");

            // Off: everything back to the BIOS
            engine.Apply(cmd("{\"enabled\":false}"));
            run(1, 60, 40);
            check(sims.All(x => x.Fan.Applied < 0 && !x.Fan.Software), "turning fan control off hands every fan back");

            // Readings that keep failing: the BIOS gets the fans until they work again
            engine.Apply(cmd("{\"preset\":\"balanced\"}"));
            engine.readTemperatures = () => new KeyValuePair<double, double>(60, 40);
            engine.TryTick();
            check(a.Fan.Software, "a working engine drives the fans");
            engine.readTemperatures = () => { throw new InvalidOperationException("sensor gone"); };
            engine.TryTick();
            check(a.Fan.Software, "one failed reading changes nothing");
            for(int i = 0; i < 4; i++) engine.TryTick();
            check(sims.All(x => !x.Fan.Software && x.Fan.Applied < 0), "readings that keep failing hand every fan back");
            engine.readTemperatures = () => new KeyValuePair<double, double>(60, 40);
            engine.TryTick();
            check(a.Fan.Software, "fans are taken over again once readings work");

            var watch = new StallWatch(3);
            check(!watch.Stalled(0) && !watch.Stalled(0) && !watch.Stalled(0) && !watch.Stalled(1), "a slow tick is not a hang");
            check(!watch.Stalled(1) && !watch.Stalled(1) && watch.Stalled(1), "a tick that never ends is noticed");

            // A damaged settings file: the copy kept beside it is used instead
            engine.Apply(cmd("{\"preset\":\"performance\"}"));
            engine.Apply(cmd("{\"preset\":\"quiet\"}"));
            File.WriteAllText(config, "{ \"enabled\": tr");
            check(new FanEngine(config, log).preset == "performance", "a damaged settings file falls back to its backup");

            SelfTestCooler(log, check);

            check(Program.SelfTestPipe(engine, log), "a program that connects and says nothing can't block the others");

            cleanup();

            Console.WriteLine(failures == 0 ? "All fan control self-tests passed" : $"{failures} self-test(s) failed");
            return failures == 0 ? 0 : 1;
        }

        //--------------------------------------------------------------------//
        // An AIO the service drives: its pump and block fan, radiator fans   //
        // on the CPU header and one case fan                                 //
        //--------------------------------------------------------------------//
        static void SelfTestCooler(Log log, Action<bool, string> check)
        {
            string config = Path.Combine(Path.GetTempPath(), "trapshack-fans-selftest-" + Guid.NewGuid().ToString("N") + ".json");
            var    engine = new FanEngine(config, log) { opened = true, testSeconds = 1.0 };
            engine.bridge.Offline = true;

            Func<string, JsonObject> cmd = text => JsonNode.Parse(text) as JsonObject;

            // As the service lists them; a cooler's own carry its liquid temperature
            Action<double> list = liquid =>
            {
                string reading = double.IsNaN(liquid) ? "" : ",\"liquid\":" + liquid.ToString(System.Globalization.CultureInfo.InvariantCulture);
                var    listed  = (JsonArray)JsonNode.Parse(
                    "[{\"id\":\"aio:pump\",\"name\":\"Pump\",\"rpm\":2400,\"min\":20,\"pump\":true,\"own_switch\":true" + reading + "},"
                  + "{\"id\":\"aio:fan\",\"name\":\"Block fan\",\"rpm\":1500,\"min\":30,\"own_switch\":true" + reading + "},"
                  + "{\"id\":\"hub:pump\",\"name\":\"Other pump\",\"rpm\":2400,\"min\":20,\"pump\":true" + reading + "},"
                  + "{\"id\":\"rad\",\"name\":\"CPU Fan\",\"rpm\":900},{\"id\":\"case\",\"name\":\"System Fan 1\",\"rpm\":900}]");
                engine.RefreshExternal(listed);
            };
            list(30);
            Func<string, Fan> fan = id => engine.fans.First(f => f.Id == id);

            double biggestRise = 0, biggestDrop = 0;
            int    pumpChanges = 0;
            Action<int, double, double> run = (seconds, cpu, liquid) =>
            {
                for(int i = 0; i < seconds; i++)
                {
                    lock(engine.sync)
                    {
                        double before = fan("aio:pump").Applied;
                        list(liquid);
                        engine.cpuTemp = cpu;
                        engine.gpuTemp = 40;
                        engine.Step();
                        engine.pendingSets.Clear();
                        engine.pendingReleases.Clear();

                        double change = before < 0 ? 0 : fan("aio:pump").Applied - before;
                        biggestRise = Math.Max(biggestRise, change);
                        biggestDrop = Math.Max(biggestDrop, -change);
                        if(change != 0) pumpChanges++;
                    }
                }
            };
            Action watchPump = () => { biggestRise = 0; biggestDrop = 0; pumpChanges = 0; };

            // Its switch on the Screens page is what hands it over, not the one for case fans
            run(30, 50, 30);
            check(fan("aio:pump").Applied == 60 && fan("aio:fan").Software, $"a cooler switched on runs on Balanced with fan control off (pump {fan("aio:pump").Applied:0}%)");
            check(!fan("case").Software && !fan("rad").Software && !fan("hub:pump").Software, "and nothing else is touched");

            // Its own preset, whatever the case fans are on
            engine.Apply(cmd("{\"preset\":\"balanced\"}"));
            foreach(string id in new[] { "aio:pump", "aio:fan" }) engine.Apply(cmd("{\"fan\":{\"id\":\"" + id + "\",\"preset\":\"quiet\"}}"));
            run(60, 50, 30);
            check(fan("aio:pump").Applied == 50 && fan("aio:fan").Applied < 33, $"a cooler on Quiet (pump {fan("aio:pump").Applied:0}%, block fan {fan("aio:fan").Applied:0}%)");
            check(engine.preset == "balanced" && fan("case").Applied > 34, "leaves the case fans on Balanced");
            engine.SaveConfig();
            check(new FanEngine(config, log).settings["aio:pump"].Preset == "quiet", "a cooler's own preset is kept after a restart");
            engine.Apply(cmd("{\"preset\":\"performance\"}"));
            run(60, 50, 30);
            check(fan("aio:pump").Applied == 75, $"a preset for everything takes the cooler along (pump {fan("aio:pump").Applied:0}%)");
            engine.Apply(cmd("{\"preset\":\"balanced\"}"));
            run(60, 50, 30);

            // Wear and noise: an hour of gaming with a busy CPU and warming liquid
            watchPump();
            for(int minute = 0; minute < 60; minute++)
            {
                double liquid = 30 + Math.Min(8.0, minute * 0.4);
                run(20, 82, liquid);
                run(20, 62, liquid + 0.3);
                run(20, 74, liquid - 0.2);
            }
            check(pumpChanges == 0, $"the pump holds one speed through an hour of gaming ({pumpChanges} changes)");
            check(fan("aio:fan").Applied > 60 && fan("rad").Applied > 60, $"the radiator and block fans speed up with the liquid ({fan("rad").Applied:0}% / {fan("aio:fan").Applied:0}%)");

            // Liquid past 40 degrees: more flow, in gentle steps, and back the same way
            run(60, 74, 45);
            check(fan("aio:pump").Applied == 100, $"hot liquid brings the pump to full (got {fan("aio:pump").Applied:0}%)");
            run(120, 50, 32);
            check(fan("aio:pump").Applied == 60, $"and it comes back down (got {fan("aio:pump").Applied:0}%)");
            check(biggestRise <= 3.01 && biggestDrop <= 1.01, $"the pump never jumps (up {biggestRise:0.0}%, down {biggestDrop:0.0}% a second)");

            // A liquid temperature sitting on a step doesn't make the pump hunt
            run(60, 50, 41);
            watchPump();
            for(int i = 0; i < 120; i++) run(1, 50, i % 4 < 2 ? 41.3 : 40.7);
            check(pumpChanges <= 5, $"a wobbling liquid temperature keeps the pump steady ({pumpChanges} changes)");

            // A CPU close to its limit is cooled hard even while the liquid is cool
            run(60, 50, 30);
            run(60, 93, 30);
            check(fan("rad").Applied > 75 && fan("aio:pump").Applied > 85, $"a very hot CPU speeds everything up (radiator {fan("rad").Applied:0}%, pump {fan("aio:pump").Applied:0}%)");

            // No liquid reading: the CPU leads
            run(90, 50, double.NaN);
            double idle = fan("rad").Applied;
            run(60, 80, double.NaN);
            check(fan("rad").Applied > idle + 20 && fan("aio:pump").Applied == 60, $"without a liquid reading the radiator follows the CPU ({idle:0}% -> {fan("rad").Applied:0}%)");

            // A curve drawn while it followed the liquid stays on the liquid's scale
            run(60, 50, 30);
            engine.Apply(cmd("{\"fan\":{\"id\":\"rad\",\"mode\":\"curve\",\"curve\":[[29,30],[34,45],[38,70],[42,100]]}}"));
            run(60, 60, 30);
            check(fan("rad").Applied < 40, $"a curve drawn for the liquid is read for the liquid (got {fan("rad").Applied:0}%)");

            foreach(string leftover in new[] { config, config + ".bak" }) File.Delete(leftover);
        }

        //--------------------------------------------------------------------//
        // What this fan should do this tick. NaN hands it to the BIOS / card //
        //--------------------------------------------------------------------//
        double Plan(Fan fan, bool critical)
        {
            FanSettings s = SettingsFor(fan);

            if(fan.IdentifyUntil > DateTime.UtcNow)
            {
                fan.Instant = true;
                return 100.0;
            }

            // A cooler on the Screens page has its own switch
            if((!enabled && !fan.OwnSwitch) || s.Mode == "auto")
            {
                return double.NaN;
            }

            // Graphics card fans stay with the card (NVIDIA / AMD) on every
            // preset, Full speed and the safety step included: the card runs
            // its own thermal protection. Only a fan the user sets to a fixed
            // speed or their own curve is taken over.
            if(fan.IsGpu && s.Mode == "preset")
            {
                return double.NaN;
            }

            double target;

            if(critical || PresetOf(fan) == "full")
            {
                target = 100.0;
            }
            else if(s.Mode == "fixed")
            {
                target = s.Fixed;
            }
            else if(IsPump(fan, s) && s.Mode != "curve")
            {
                target = PumpPercent(fan);
            }
            else
            {
                target = CurvePercent(fan, s);

                if(double.IsNaN(target))
                {
                    // No temperature reading: let the BIOS keep it safe
                    return double.NaN;
                }
            }

            target = Math.Max(target, Floor(fan, s));
            target = Math.Min(target, (!fan.External && fan.Control.MaxSoftwareValue > 0) ? fan.Control.MaxSoftwareValue : 100.0);

            return target;
        }

        //--------------------------------------------------------------------//
        // The preset a fan runs on: its own, or the one for everything. With //
        // fan control off only a switched-on cooler asks: it gets Balanced   //
        //--------------------------------------------------------------------//
        string PresetOf(Fan fan)
        {
            return SettingsFor(fan).Preset ?? (enabled ? preset : "balanced");
        }

        // Fans without a curve of their own run on Balanced under Custom
        string CurveKey(Fan fan)
        {
            string key = PresetOf(fan);
            return IsPreset(key) ? key : "balanced";
        }

        double PumpPercent(Fan fan)
        {
            double level = PumpLevels[CurveKey(fan)];
            double cpu   = double.IsNaN(cpuControl) ? 0 : cpuControl;

            // The liquid says when more flow helps. A CPU that jumps about says
            // little while the liquid is cool, so then only near its limit
            double wanted = double.IsNaN(liquidControl)
                          ? Evaluate(new[] { new[] { 80.0, level }, new[] { 90.0, 100.0 } }, cpu)
                          : Math.Max(Evaluate(new[] { new[] { 40.0, level }, new[] { 45.0, 100.0 } }, liquidControl),
                                     Evaluate(new[] { new[] { 88.0, level }, new[] { 95.0, 100.0 } }, cpu));

            return Math.Ceiling(wanted / PumpLevelStep - 0.01) * PumpLevelStep;
        }

        string SourceFor(Fan fan, FanSettings s)
        {
            if(s.Source != null) return s.Source;
            if(fan.IsGpu)        return "gpu";

            // Case fans clear heat from everything. A CPU cooler follows the CPU,
            // or the liquid once an AIO reports it: that is what its radiator
            // cools, and it never jumps. An own curve stays on the scale it was drawn for
            string name   = ((s.Name ?? "") + " " + (fan.AutoName ?? "")).ToLowerInvariant();
            bool   cooler = fan.OfCooler || name.Contains("cpu") || name.Contains("pump") || name.Contains("aio") || name.Contains("radiator");
            return !cooler ? "max" : (s.Mode != "curve" && !double.IsNaN(liquidTemp)) ? "liquid" : "cpu";
        }

        double CurvePercent(Fan fan, FanSettings s)
        {
            string source = SourceFor(fan, s);

            // No liquid reading (cooler unplugged or busy): CPU and graphics card instead.
            // A curve drawn for the liquid is on the liquid's scale, so the presets step in
            bool noLiquid = source == "liquid" && double.IsNaN(liquidControl);
            if(noLiquid)
            {
                source = "max";
            }

            if(s.Mode == "curve" && s.Curve != null && s.Curve.Count >= 2 && !noLiquid)
            {
                double temp = source == "liquid" ? liquidControl
                            : source == "gpu" ? gpuControl
                            : source == "cpu" ? cpuControl
                            : double.IsNaN(cpuControl) ? cpuControl : MaxOf(cpuControl, gpuControl);
                return double.IsNaN(temp) ? double.NaN : Evaluate(s.Curve.ToArray(), temp);
            }

            string key = CurveKey(fan);
            double cpu = double.IsNaN(cpuControl) ? double.NaN : Evaluate(CpuPresets[key], cpuControl);
            double gpu = double.IsNaN(gpuControl) ? double.NaN : Evaluate(GpuPresets[key], gpuControl);

            switch(source)
            {
                // Cool liquid and a CPU near its limit: cool hard all the same
                case "liquid": return MaxOf(Evaluate(LiquidPresets[key], liquidControl),
                                            double.IsNaN(cpuControl) ? double.NaN : Evaluate(new[] { new[] { 85.0, 0.0 }, new[] { 95.0, 100.0 } }, cpuControl));
                case "gpu": return gpu;
                case "cpu": return cpu;
                // Each heat source on its own scale. Never on the graphics card
                // alone: these fans cool the CPU too (no graphics card is fine)
                default:    return double.IsNaN(cpu) ? cpu : MaxOf(cpu, gpu);
            }
        }

        static double MaxOf(double a, double b)
        {
            if(double.IsNaN(a)) return b;
            if(double.IsNaN(b)) return a;
            return Math.Max(a, b);
        }

        //--------------------------------------------------------------------//
        // RPM sync: fans on different controllers (motherboard, Lian Li,     //
        // Corsair...) spin at the same real speed. Each case fan following   //
        // the same curve is steered by its own RPM reading towards one       //
        // shared RPM that every fan in the group can reach.                  //
        //--------------------------------------------------------------------//
        void SyncRpm(double dt)
        {
            // Matching only ever slows fans down. The slowest fan in a group
            // (the one spinning slowest at the preset speed) stays exactly on
            // the preset; the faster ones ease down until they spin at the
            // same RPM. No fan ever runs faster than its preset asks, so this
            // can never be louder than leaving it off, and it needs no guess
            // at anyone's top speed.
            var groups = new Dictionary<long, List<Fan>>();

            foreach(Fan fan in fans)
            {
                FanSettings s = SettingsFor(fan);
                bool eligible = !double.IsNaN(fan.Planned) && !fan.Instant && !fan.IsGpu && !IsPump(fan, s)
                             && (s.Mode == "preset" || s.Mode == "curve")
                             && fan.EverSpun && !double.IsNaN(fan.SmoothRpm) && fan.SmoothRpm > 0;

                if(!eligible)
                {
                    fan.ClearSync();
                    continue;
                }

                long key = (long)Math.Round(fan.Planned);
                if(!groups.TryGetValue(key, out List<Fan> list)) groups[key] = list = new List<Fan>();
                list.Add(fan);
            }

            foreach(List<Fan> group in groups.Values)
            {
                if(group.Count < 2)
                {
                    foreach(Fan fan in group) { fan.ClearSync(); }
                    continue;
                }

                double cap = group[0].Planned;

                // Keep the leader; a new group starts from its slowest fan
                Fan leader = group.FirstOrDefault(f => f.SyncLeader) ?? group.OrderBy(f => f.SmoothRpm).First();

                foreach(Fan fan in group)
                {
                    fan.SyncLeader = (fan == leader);

                    // Start from where the fan already is, so turning this on never jumps
                    if(double.IsNaN(fan.SyncPercent)) fan.SyncPercent = fan.Applied >= 0 ? Math.Min(fan.Applied, 100.0) : cap;
                }

                // The leader follows the preset at the normal gentle pace
                double lead = leader.SyncPercent;
                lead = (cap > lead) ? Math.Min(cap, lead + StepUp(leader) * dt) : Math.Max(cap, lead - StepDown(leader) * dt);
                leader.SyncPercent    = lead;
                leader.SyncLagSeconds = 0;

                double target   = leader.SmoothRpm;
                double deadband = Math.Max(25.0, target * 0.025);
                Fan    slower   = null;

                foreach(Fan fan in group)
                {
                    FanSettings s     = SettingsFor(fan);
                    double      floor = Math.Min(lead, Floor(fan, s));

                    if(fan != leader)
                    {
                        double error = target - fan.SmoothRpm;

                        if(Math.Abs(error) > deadband)
                        {
                            double step = error / Math.Max(target, 300.0) * Math.Max(fan.SyncPercent, 10.0) * 0.5;
                            step = Math.Max(-StepDown(fan) * 2 * dt, Math.Min(StepUp(fan) * dt, step));
                            fan.SyncPercent = fan.SyncPercent + step;
                        }

                        fan.SyncPercent = Math.Max(floor, Math.Min(lead, fan.SyncPercent));

                        // Level with the leader and still slower: it is the real slowest fan
                        bool lagging = fan.SyncPercent >= lead - 0.5 && fan.SmoothRpm < target - deadband;
                        fan.SyncLagSeconds = lagging ? fan.SyncLagSeconds + dt : 0;

                        if(fan.SyncLagSeconds >= 4 && (slower == null || fan.SmoothRpm < slower.SmoothRpm))
                        {
                            slower = fan;
                        }
                    }

                    fan.SyncTargetRpm = target;
                    fan.Planned       = fan.SyncPercent;
                    fan.Instant       = true;      // the loop above is already gentle
                }

                if(slower != null)
                {
                    leader.SyncLeader     = false;
                    slower.SyncLeader     = true;
                    slower.SyncLagSeconds = 0;
                }
            }
        }

        double MaxRpmOf(Fan fan, FanSettings s)
        {
            return s.MaxRpm > 0 ? s.MaxRpm : fan.EstimatedMax;
        }

        //--------------------------------------------------------------------//
        // Learn each fan as it runs: its real top and bottom speed, and the  //
        // lowest setting it keeps spinning at. No test runs, no noise.       //
        //--------------------------------------------------------------------//
        void Learn(Fan fan, double dt)
        {
            FanSettings s   = SettingsFor(fan);
            double      rpm = CurrentRpm(fan);

            if(double.IsNaN(rpm))
            {
                return;
            }

            fan.SmoothRpm = double.IsNaN(fan.SmoothRpm) ? rpm : fan.SmoothRpm + (rpm - fan.SmoothRpm) * 0.5;

            if(rpm > 0)
            {
                fan.EverSpun = true;
            }

            if(!fan.Software || fan.Applied < 0)
            {
                fan.StableSeconds = 0;
                fan.StallSeconds  = 0;
                fan.LastApplied   = -1;
                return;
            }

            fan.StableSeconds = (Math.Abs(fan.Applied - fan.LastApplied) < 1.0) ? fan.StableSeconds + dt : 0;
            fan.LastApplied   = fan.Applied;

            if(fan.StableSeconds >= 3 && rpm > 0)
            {
                if(fan.Applied >= 95)
                {
                    s.MaxRpm = s.MaxRpm > 0 ? s.MaxRpm * 0.8 + rpm * 0.2 : rpm;
                    dirty = true;
                }
                else if(fan.Applied <= Floor(fan, s) + 2)
                {
                    s.MinRpm = s.MinRpm > 0 ? s.MinRpm * 0.8 + rpm * 0.2 : rpm;
                    dirty = true;
                }

                // Until a full-speed reading exists, estimate from what we see
                double estimate = rpm * 100.0 / Math.Max(fan.Applied, 25.0);
                fan.EstimatedMax = double.IsNaN(fan.EstimatedMax) ? estimate : fan.EstimatedMax * 0.9 + estimate * 0.1;
            }

            // A fan that stopped at this setting gets a higher minimum
            if(fan.EverSpun && rpm == 0 && fan.Applied >= 1 && fan.StableSeconds >= 1)
            {
                fan.StallSeconds += dt;

                if(fan.StallSeconds >= 4)
                {
                    s.StallFloor = Math.Min(60.0, Math.Max(s.StallFloor, fan.Applied + 10.0));
                    fan.StallSeconds = 0;
                    dirty = true;
                    log.Write($"{fan.AutoName} stopped at {Math.Round(fan.Applied)}%, its minimum is now {Math.Round(s.StallFloor)}%");
                }
            }
            else
            {
                fan.StallSeconds = 0;
            }
        }

        static double CurrentRpm(Fan fan)
        {
            if(fan.External)
            {
                return fan.ExternalRpm >= 0 ? fan.ExternalRpm : double.NaN;
            }

            return (fan.Rpm != null && fan.Rpm.Value.HasValue) ? fan.Rpm.Value.Value : double.NaN;
        }

        void Write(Fan fan, double target, bool immediate, double dt)
        {
            fan.Target = target;

            double next;

            if(fan.Applied < 0 || immediate)
            {
                next = target;
            }
            else if(target > fan.Applied)
            {
                next = Math.Min(target, fan.Applied + StepUp(fan) * dt);
            }
            else if(fan.Applied - target < HoldBand && SettingsFor(fan).Mode != "fixed" && !IsPump(fan, SettingsFor(fan)))
            {
                // A tiny drop isn't worth the change in sound (automatic
                // speeds only: a speed the user typed in is met exactly, and so
                // is a pump's, which already moves in steps)
                next = fan.Applied;
            }
            else
            {
                next = Math.Max(target, fan.Applied - StepDown(fan) * dt);
            }

            if(fan.External)
            {
                // Sent every tick: the service hands a fan back if we go quiet
                pendingSets.Add(new KeyValuePair<string, int>(fan.Id, (int)Math.Round(next)));
                fan.Software = true;
            }
            else
            {
                // Compared with what the hardware was last given, not with the
                // last step: many small steps must still add up at the fan
                int percent = (int)Math.Round(next);

                if(!fan.Software || percent != fan.Sent)
                {
                    fan.Control.SetSoftware(percent);
                    fan.Sent     = percent;
                    fan.Software = true;
                }
            }

            fan.Applied = next;
        }

        void HandBack(Fan fan)
        {
            if(fan.Software)
            {
                if(fan.External) pendingReleases.Add(fan.Id);
                else             fan.Control.SetDefault();
                fan.Software = false;
            }

            fan.Applied       = -1;
            fan.Target        = -1;
            fan.ClearSync();
        }

        static bool IsPump(Fan fan, FanSettings s)
        {
            string name = ((s.Name ?? "") + " " + (fan.AutoName ?? "")).ToLowerInvariant();
            return fan.ExternalPump || name.Contains("pump") || (name.Contains("aio") && !name.Contains("fan"));
        }

        static double Floor(Fan fan, FanSettings s)
        {
            double floor = IsPump(fan, s) ? 50.0 : 20.0;

            if(fan.External)
            {
                floor = Math.Max(floor, fan.ExternalMin);
            }
            else if(fan.IsGpu && fan.Control.MinSoftwareValue > floor)
            {
                // Graphics cards: the card's own minimum (many stop below ~30 %)
                floor = fan.Control.MinSoftwareValue;
            }

            // Learned: this fan stopped spinning lower than this
            return Math.Max(floor, s.StallFloor);
        }

        static double Evaluate(double[][] curve, double temp)
        {
            if(temp <= curve[0][0])
            {
                return curve[0][1];
            }

            for(int i = 1; i < curve.Length; i++)
            {
                if(temp <= curve[i][0])
                {
                    double t0 = curve[i - 1][0], p0 = curve[i - 1][1];
                    double t1 = curve[i][0],     p1 = curve[i][1];
                    return (t1 <= t0) ? p1 : p0 + (p1 - p0) * (temp - t0) / (t1 - t0);
                }
            }

            return curve[curve.Length - 1][1];
        }

        //--------------------------------------------------------------------//
        // Fans driven through the TrapShack service (Lian Li wireless):      //
        // picked up when they appear, dropped when they go away              //
        //--------------------------------------------------------------------//
        void RefreshExternal(JsonArray list)
        {
            var present = new HashSet<string>();
            liquidTemp = double.NaN;

            foreach(JsonNode node in list)
            {
                if(!(node is JsonObject o) || !(o["id"] is JsonValue idValue) || !idValue.TryGetValue(out string id))
                {
                    continue;
                }

                present.Add(id);

                // The warmest liquid when there are two coolers
                if(o["liquid"] is JsonValue lv && lv.TryGetValue(out double liquid) && liquid > 0 && liquid < 100)
                {
                    liquidTemp = double.IsNaN(liquidTemp) ? liquid : Math.Max(liquidTemp, liquid);
                }

                Fan fan = fans.FirstOrDefault(f => f.External && f.Id == id);

                if(fan == null)
                {
                    fan = new Fan
                    {
                        Id           = id,
                        External     = true,
                        HardwareName = Text(o, "hardware", "Wireless"),
                        AutoName     = Text(o, "name", "Wireless fans"),
                    };

                    fans.Add(fan);
                    log.Write($"Found {fan.HardwareName} / {fan.AutoName}");
                }

                fan.ExternalRpm     = Number(o, "rpm", -1);
                fan.ExternalPercent = Number(o, "percent", -1);
                fan.ExternalMin     = Number(o, "min", 0);
                fan.ExternalPump    = o["pump"] is JsonValue p && p.TryGetValue(out bool pump) && pump;
                fan.OfCooler        = fan.OfCooler || o.ContainsKey("liquid");    // also while a reading is missing
                fan.OwnSwitch       = o["own_switch"] is JsonValue w && w.TryGetValue(out bool own) && own;
            }

            int removed = fans.RemoveAll(f => f.External && !present.Contains(f.Id));

            if(removed > 0)
            {
                log.Write($"{removed} wireless fan group(s) went away");
            }

            if(fans.Count > 0 && error.StartsWith("No controllable fans"))
            {
                error = "";
            }
        }

        static string Text(JsonObject o, string key, string fallback)
        {
            return o[key] is JsonValue v && v.TryGetValue(out string text) && !string.IsNullOrWhiteSpace(text) ? text : fallback;
        }

        static double Number(JsonObject o, string key, double fallback)
        {
            return o[key] is JsonValue v && v.TryGetValue(out double number) ? number : fallback;
        }

        //--------------------------------------------------------------------//
        // Read every sensor: the CPU's temperature, then the graphics card's //
        //--------------------------------------------------------------------//
        KeyValuePair<double, double> ReadTemperatures()
        {
            computer.Accept(visitor);

            if(controllersOpened)
            {
                controllers.Accept(visitor);
            }

            double cpu = double.NaN, gpu = double.NaN, cpuBusy = double.NaN, gpuBusy = double.NaN;

            foreach(IHardware hardware in AllHardware())
            {
                if(hardware.HardwareType == HardwareType.Cpu)
                {
                    double t = PickTemp(hardware, new[] { "Core (Tctl/Tdie)", "CPU Package", "Package", "Tctl", "Tdie", "Core Max" }, out string name);
                    if(!double.IsNaN(t) && (double.IsNaN(cpu) || t > cpu)) { cpu = t; cpuName = hardware.Name; }
                    cpuBusy = Busier(cpuBusy, hardware, "CPU Total");
                }
                else if(IsGpu(hardware.HardwareType))
                {
                    double t = PickTemp(hardware, new[] { "GPU Core", "GPU Hot Spot" }, out string name);
                    if(!double.IsNaN(t) && (double.IsNaN(gpu) || t > gpu)) { gpu = t; gpuName = hardware.Name; }
                    gpuBusy = Busier(gpuBusy, hardware, "GPU Core");
                }
            }

            lock(sync)
            {
                cpuLoad = cpuBusy;
                gpuLoad = gpuBusy;
            }

            return new KeyValuePair<double, double>(cpu, gpu);
        }

        //--------------------------------------------------------------------//
        // Noise smoothing. CPUs jump 20-30 C for a second or two whenever a  //
        // game, tab or app opens; chasing that is what makes fans rev up and //
        // down. Rising heat only counts once it has lasted the whole window  //
        // (the lowest reading in it), then eases in. Falling heat is followed //
        // straight away; the fans themselves slow down gently. Safety never  //
        // waits: it reads the real temperature.                              //
        //--------------------------------------------------------------------//
        double SpikeWindow()
        {
            switch(preset)
            {
                case "quiet":       return 8.0;
                case "performance": return 2.0;
                default:            return 5.0;
            }
        }

        double Settle(Queue<KeyValuePair<double, double>> window, double control, double measured, double dt, double hysteresis)
        {
            if(double.IsNaN(measured))
            {
                window.Clear();
                return double.NaN;
            }

            window.Enqueue(new KeyValuePair<double, double>(clock, measured));

            double span = SpikeWindow();
            while(window.Count > 1 && window.Peek().Key < clock - span) window.Dequeue();

            if(double.IsNaN(control))
            {
                return measured;
            }

            // Only heat that held for the whole window
            double held = window.Min(x => x.Value);

            if(held > control)
            {
                double tau = (preset == "performance") ? 2.0 : 4.0;
                return control + (held - control) * (1.0 - Math.Exp(-dt / tau));
            }

            // Cooling: only once it has dropped past the hysteresis, then eased
            double floor = measured + hysteresis;
            if(floor >= control)
            {
                return control;
            }
            return control - (control - floor) * (1.0 - Math.Exp(-dt / 2.0));
        }

        // How busy it is, in percent: the busiest one, with two graphics cards
        static double Busier(double soFar, IHardware hardware, string name)
        {
            ISensor load = hardware.Sensors.FirstOrDefault(s => s.SensorType == SensorType.Load && s.Name == name && s.Value.HasValue);
            return load == null || load.Value.Value <= soFar ? soFar : Math.Min(100.0, load.Value.Value);
        }

        static double PickTemp(IHardware hardware, string[] preferred, out string name)
        {
            name = null;

            foreach(string wanted in preferred)
            {
                ISensor match = hardware.Sensors.FirstOrDefault(s => s.SensorType == SensorType.Temperature && s.Value.HasValue
                                                                  && string.Equals(s.Name, wanted, StringComparison.OrdinalIgnoreCase));
                if(match != null && match.Value.Value > 0 && match.Value.Value < 150)
                {
                    name = match.Name;
                    return match.Value.Value;
                }
            }

            double best = double.NaN;

            foreach(ISensor s in hardware.Sensors)
            {
                if(s.SensorType != SensorType.Temperature || !s.Value.HasValue) continue;
                if(s.Name.IndexOf("Distance", StringComparison.OrdinalIgnoreCase) >= 0) continue;
                if(s.Value.Value <= 0 || s.Value.Value >= 150) continue;
                if(double.IsNaN(best) || s.Value.Value > best) { best = s.Value.Value; name = s.Name; }
            }

            return best;
        }

        FanSettings SettingsFor(Fan fan)
        {
            if(!settings.TryGetValue(fan.Id, out FanSettings s))
            {
                s = new FanSettings();
                settings[fan.Id] = s;
            }

            return s;
        }

        //--------------------------------------------------------------------//
        // Give every fan back to the BIOS (exit, crash, service stop)        //
        //--------------------------------------------------------------------//
        public void Release()
        {
            lock(sync)
            {
                if(released)
                {
                    return;
                }

                released = true;

                // The motherboard's own first: nothing else can hand those back
                foreach(Fan fan in fans.Where(f => !f.External))
                {
                    try
                    {
                        fan.Control.SetDefault();
                    }
                    catch(Exception e)
                    {
                        log.Write($"{fan.AutoName} could not be handed back: {e.Message}");
                    }
                }

                // The service also hands these back by itself when the engine goes quiet
                fans.Where(f => f.External && f.Software).All(f => bridge.Release(f.Id));

                try { computer.Close(); } catch { }
                if(controllersOpened) { try { controllers.Close(); } catch { } }

                log.Write("Fans handed back to the BIOS");
            }
        }

        //--------------------------------------------------------------------//
        // Commands from the app                                              //
        //--------------------------------------------------------------------//
        public JsonObject Status()
        {
            lock(sync)
            {
                lastWatched = DateTime.UtcNow;

                var list = new JsonArray();

                foreach(Fan fan in fans)
                {
                    FanSettings s = SettingsFor(fan);
                    var curve = new JsonArray();

                    if(s.Curve != null)
                    {
                        foreach(double[] point in s.Curve) curve.Add(new JsonArray(point[0], point[1]));
                    }

                    list.Add(new JsonObject
                    {
                        ["id"]       = fan.Id,
                        ["name"]     = s.Name ?? fan.AutoName,
                        ["auto_name"]= fan.AutoName,
                        ["hardware"] = fan.HardwareName,
                        ["gpu"]      = fan.IsGpu,
                        ["rpm"]      = fan.External ? Math.Round(fan.ExternalRpm) : (fan.Rpm != null && fan.Rpm.Value.HasValue ? Math.Round(fan.Rpm.Value.Value) : -1),
                        ["has_rpm"]  = fan.External || fan.Rpm != null,
                        ["percent"]  = fan.External ? Math.Round(fan.ExternalPercent) : (fan.ControlSensor.Value.HasValue ? Math.Round(fan.ControlSensor.Value.Value) : -1),
                        ["target"]   = Math.Round(fan.Target),
                        ["software"] = fan.Software,
                        ["ever_spun"]= fan.External || fan.EverSpun,
                        ["mode"]     = s.Mode,
                        ["preset"]   = PresetOf(fan) == "full" ? "full" : CurveKey(fan),
                        ["source"]   = SourceFor(fan, s),
                        ["pump"]     = IsPump(fan, s),
                        ["own_switch"] = fan.OwnSwitch,
                        ["card_auto"]= fan.IsGpu && s.Mode == "preset",
                        ["synced"]   = !double.IsNaN(fan.SyncTargetRpm),
                        ["target_rpm"] = double.IsNaN(fan.SyncTargetRpm) ? -1 : Math.Round(fan.SyncTargetRpm),
                        ["max_rpm"]  = s.MaxRpm > 0 ? Math.Round(s.MaxRpm) : -1,
                        ["fixed"]    = s.Fixed,
                        ["curve"]    = curve,
                        ["floor"]    = Floor(fan, s),
                    });
                }

                bool blind    = opened && enabled && fans.Count > 0 && double.IsNaN(cpuTemp);
                bool gpuBlind = opened && enabled && double.IsNaN(gpuTemp) && fans.Any(f =>
                {
                    FanSettings fs = SettingsFor(f);
                    return !f.IsGpu && (fs.Mode == "preset" || fs.Mode == "curve") && SourceFor(f, fs) == "gpu";
                });

                return new JsonObject
                {
                    ["ok"]        = true,
                    ["ready"]     = opened || !string.IsNullOrEmpty(error),
                    ["enabled"]   = enabled,
                    ["preset"]    = preset,
                    ["sync_rpm"]  = syncRpm,
                    ["cpu"]       = double.IsNaN(cpuTemp) ? (JsonNode)null : Math.Round(cpuTemp, 1),
                    ["gpu"]       = double.IsNaN(gpuTemp) ? (JsonNode)null : Math.Round(gpuTemp, 1),
                    ["cpu_load"]  = double.IsNaN(cpuLoad) ? (JsonNode)null : Math.Round(cpuLoad),
                    ["gpu_load"]  = double.IsNaN(gpuLoad) ? (JsonNode)null : Math.Round(gpuLoad),
                    ["liquid"]    = double.IsNaN(liquidTemp) ? (JsonNode)null : Math.Round(liquidTemp, 1),
                    ["cpu_name"]  = cpuName,
                    ["gpu_name"]  = gpuName,
                    ["critical"]  = (!double.IsNaN(cpuTemp) && cpuTemp >= CpuCritical) || (!double.IsNaN(gpuTemp) && gpuTemp >= GpuCritical),
                    ["error"]     = error.Length > 0 ? error : blind ? NoCpuTemperature : gpuBlind ? NoGpuTemperature : "",
                    ["fans"]      = list,
                };
            }
        }

        public void Apply(JsonObject command)
        {
            lock(sync)
            {
                if(command["enabled"] is JsonValue e && e.TryGetValue(out bool on))
                {
                    enabled = on;
                }

                if(command["sync_rpm"] is JsonValue syncValue && syncValue.TryGetValue(out bool matchSpeeds))
                {
                    syncRpm = matchSpeeds;
                }

                if(command["preset"] is JsonValue p && p.TryGetValue(out string name)
                && (IsPreset(name) || name == "full" || name == "custom"))
                {
                    preset  = name;
                    enabled = true;

                    // A preset puts every fan on the preset curve, remembering
                    // a fan's own setting; Custom gives that back
                    foreach(FanSettings s in settings.Values)
                    {
                        if(name != "custom") s.Preset = null;

                        if(name == "custom")
                        {
                            if(s.Own != null && s.Mode == "preset") s.Mode = s.Own;
                            s.Own = null;
                        }
                        else if(s.Mode != "auto")
                        {
                            if(s.Mode == "fixed" || s.Mode == "curve") s.Own = s.Mode;
                            s.Mode = "preset";
                        }
                    }
                }

                if(command["fan"] is JsonObject f && f["id"] is JsonValue idValue && idValue.TryGetValue(out string id))
                {
                    if(!settings.TryGetValue(id, out FanSettings s))
                    {
                        s = new FanSettings();
                        settings[id] = s;
                    }

                    if(f["name"] is JsonValue n && n.TryGetValue(out string newName))
                    {
                        newName = newName.Trim();
                        s.Name = newName.Length == 0 ? null : (newName.Length > 40 ? newName.Substring(0, 40) : newName);
                    }

                    if(f["mode"] is JsonValue m && m.TryGetValue(out string mode) && (mode == "preset" || mode == "fixed" || mode == "curve" || mode == "auto"))
                    {
                        // An own curve is for what the fan follows now
                        if(mode == "curve" && s.Source == null && fans.FirstOrDefault(x => x.Id == id) is Fan drawn)
                        {
                            s.Source = SourceFor(drawn, s);
                        }

                        s.Mode = mode;
                        s.Own  = null;

                        if(mode == "fixed" || mode == "curve")
                        {
                            preset = "custom";
                        }
                    }

                    if(f["preset"] is JsonValue pr && pr.TryGetValue(out string alone) && IsPreset(alone))
                    {
                        s.Preset = alone;
                        s.Mode   = "preset";
                        s.Own    = null;
                    }

                    if(f["source"] is JsonValue src && src.TryGetValue(out string source) && (source == "cpu" || source == "gpu" || source == "max" || source == "liquid"))
                    {
                        // An own curve is drawn on one scale, the liquid's or a chip's: on the
                        // other it means something else, so the preset steps in until there is a new one
                        if(s.Source != null && (s.Source == "liquid") != (source == "liquid"))
                        {
                            s.Curve = null;
                        }
                        s.Source = source;
                    }

                    if(f["fixed"] is JsonValue fx && fx.TryGetValue(out double value))
                    {
                        s.Fixed = Math.Max(0, Math.Min(100, value));
                    }

                    if(f["curve"] is JsonArray points)
                    {
                        s.Curve = ParseCurve(points);
                    }
                }

                SaveConfig();
            }
        }

        public void Identify(string id)
        {
            lock(sync)
            {
                foreach(Fan fan in fans.Where(x => x.Id == id))
                {
                    fan.IdentifyUntil = DateTime.UtcNow.AddSeconds(5);
                }
            }
        }

        static List<double[]> ParseCurve(JsonArray points)
        {
            var curve = new List<double[]>();

            foreach(JsonNode node in points)
            {
                if(node is JsonArray pair && pair.Count == 2
                && pair[0] is JsonValue a && a.TryGetValue(out double t)
                && pair[1] is JsonValue b && b.TryGetValue(out double pct))
                {
                    curve.Add(new[] { Math.Max(0, Math.Min(110, t)), Math.Max(0, Math.Min(100, pct)) });
                }
            }

            curve.Sort((x, y) => x[0].CompareTo(y[0]));
            return curve.Count >= 2 ? curve : null;
        }

        //--------------------------------------------------------------------//
        // Settings file (next to the service's other settings)               //
        //--------------------------------------------------------------------//
        void LoadConfig()
        {
            JsonObject root = ReadConfig(configPath) ?? ReadConfig(configPath + ".bak");

            if(root == null)
            {
                return;
            }

            try
            {
                if(root["enabled"] is JsonValue e && e.TryGetValue(out bool on)) enabled = on;
                if(root["sync_rpm"] is JsonValue syncValue && syncValue.TryGetValue(out bool matchSpeeds)) syncRpm = matchSpeeds;
                if(root["preset"]  is JsonValue p && p.TryGetValue(out string name)) preset = name;

                if(root["fans"] is JsonObject list)
                {
                    foreach(KeyValuePair<string, JsonNode> entry in list)
                    {
                        if(!(entry.Value is JsonObject f)) continue;

                        var s = new FanSettings();
                        if(f["name"]   is JsonValue n  && n.TryGetValue(out string fanName)) s.Name   = fanName;
                        if(f["mode"]   is JsonValue m  && m.TryGetValue(out string mode))    s.Mode   = mode;
                        if(f["own"]    is JsonValue o  && o.TryGetValue(out string own) && (own == "fixed" || own == "curve")) s.Own = own;
                        if(f["preset"] is JsonValue pr && pr.TryGetValue(out string alone) && IsPreset(alone)) s.Preset = alone;
                        if(f["source"] is JsonValue sr && sr.TryGetValue(out string source)) s.Source = source;
                        if(f["fixed"]  is JsonValue fx && fx.TryGetValue(out double value))  s.Fixed  = value;
                        if(f["curve"]  is JsonArray c) s.Curve = ParseCurve(c);
                        if(f["max_rpm"]     is JsonValue mx && mx.TryGetValue(out double maxRpm))  s.MaxRpm     = maxRpm;
                        if(f["min_rpm"]     is JsonValue mn && mn.TryGetValue(out double minRpm))  s.MinRpm     = minRpm;
                        if(f["stall_floor"] is JsonValue sf && sf.TryGetValue(out double stall))   s.StallFloor = Math.Max(0, Math.Min(60, stall));
                        settings[entry.Key] = s;
                    }
                }
            }
            catch(Exception e)
            {
                log.Write("Could not read fan settings: " + e.Message);
            }
        }

        // Null when the file is missing or damaged
        JsonObject ReadConfig(string path)
        {
            try
            {
                return File.Exists(path) ? JsonNode.Parse(File.ReadAllText(path)) as JsonObject : null;
            }
            catch(Exception e)
            {
                log.Write("Could not read " + Path.GetFileName(path) + ": " + e.Message);
                return null;
            }
        }

        void SaveConfig()
        {
            try
            {
                var list = new JsonObject();

                foreach(KeyValuePair<string, FanSettings> entry in settings)
                {
                    FanSettings s = entry.Value;
                    var curve = new JsonArray();
                    if(s.Curve != null) foreach(double[] point in s.Curve) curve.Add(new JsonArray(point[0], point[1]));

                    list[entry.Key] = new JsonObject
                    {
                        ["name"]   = s.Name,
                        ["mode"]   = s.Mode,
                        ["own"]    = s.Own,
                        ["preset"] = s.Preset,
                        ["source"] = s.Source,
                        ["fixed"]  = s.Fixed,
                        ["curve"]  = curve,
                        ["max_rpm"]     = Math.Round(s.MaxRpm),
                        ["min_rpm"]     = Math.Round(s.MinRpm),
                        ["stall_floor"] = Math.Round(s.StallFloor),
                    };
                }

                var root = new JsonObject { ["enabled"] = enabled, ["preset"] = preset, ["sync_rpm"] = syncRpm, ["fans"] = list };
                dirty    = false;
                lastSave = DateTime.UtcNow;
                string text = root.ToJsonString(new System.Text.Json.JsonSerializerOptions { WriteIndented = true });

                // Crash-safe: write aside, keep the previous copy, then swap
                string tmp   = configPath + ".tmp";
                byte[] bytes = System.Text.Encoding.UTF8.GetBytes(text);

                using(var file = new FileStream(tmp, FileMode.Create, FileAccess.Write))
                {
                    file.Write(bytes, 0, bytes.Length);
                    file.Flush(true);   // on the disk before the swap: safe from a power cut
                }

                if(File.Exists(configPath)) File.Replace(tmp, configPath, configPath + ".bak");
                else                        File.Move(tmp, configPath);
            }
            catch(Exception e)
            {
                log.Write("Could not save fan settings: " + e.Message);
            }
        }
    }

    //------------------------------------------------------------------------//
    // Asked once a second whether the count of finished ticks still moves.    //
    // Counts its own questions, not the clock, so a PC that slept is not      //
    // taken for one that hung                                                 //
    //------------------------------------------------------------------------//
    sealed class StallWatch
    {
        readonly int limit;
        long         last = -1;
        int          same;

        public StallWatch(int limit) { this.limit = limit; }

        public bool Stalled(long done)
        {
            same = (done == last) ? same + 1 : 0;
            last = done;
            return same >= limit;
        }
    }

    //------------------------------------------------------------------------//
    // Client for the service's fan bridge (\\.\pipe\TrapShackFanBridge)    //
    //------------------------------------------------------------------------//
    sealed class ServiceBridge
    {
        const string PipeName = "TrapShackFanBridge";

        // Self-test: no service to talk to
        public bool Offline;

        public JsonArray List()
        {
            JsonObject reply = Call(new JsonObject { ["cmd"] = "list" });
            return reply?["fans"] as JsonArray;
        }

        // False when the service did not answer
        public bool Set(string id, int percent)
        {
            return null != Call(new JsonObject { ["cmd"] = "set", ["id"] = id, ["percent"] = percent });
        }

        public bool Release(string id)
        {
            return null != Call(new JsonObject { ["cmd"] = "release", ["id"] = id });
        }

        //--------------------------------------------------------------------//
        // Never waits long: a busy or missing service just means "no answer" //
        //--------------------------------------------------------------------//
        JsonObject Call(JsonObject request)
        {
            if(Offline)
            {
                return null;
            }

            try
            {
                using(var pipe = new System.IO.Pipes.NamedPipeClientStream(".", PipeName, System.IO.Pipes.PipeDirection.InOut, System.IO.Pipes.PipeOptions.Asynchronous))
                {
                    pipe.Connect(250);
                    pipe.ReadMode = System.IO.Pipes.PipeTransmissionMode.Message;

                    byte[] bytes = System.Text.Encoding.UTF8.GetBytes(request.ToJsonString());

                    if(!pipe.WriteAsync(bytes, 0, bytes.Length).Wait(1000))
                    {
                        return null;
                    }

                    var buffer = new byte[16384];
                    var data   = new MemoryStream();

                    do
                    {
                        var read = pipe.ReadAsync(buffer, 0, buffer.Length);

                        if(!read.Wait(1500) || read.Result <= 0)
                        {
                            break;
                        }

                        data.Write(buffer, 0, read.Result);
                    }
                    while(!pipe.IsMessageComplete && data.Length < 1024 * 1024);

                    if(data.Length == 0)
                    {
                        return null;
                    }

                    return JsonNode.Parse(System.Text.Encoding.UTF8.GetString(data.ToArray())) as JsonObject;
                }
            }
            catch(Exception)
            {
                return null;
            }
        }
    }

    //------------------------------------------------------------------------//
    // Hand unused memory back to Windows (the hardware scan at start-up is    //
    // the heaviest moment; afterwards the engine needs very little)           //
    //------------------------------------------------------------------------//
    static class Memory
    {
        [System.Runtime.InteropServices.DllImport("psapi.dll")]
        static extern bool EmptyWorkingSet(IntPtr process);

        public static void Trim()
        {
            try
            {
                System.Runtime.GCSettings.LargeObjectHeapCompactionMode = System.Runtime.GCLargeObjectHeapCompactionMode.CompactOnce;
                GC.Collect(GC.MaxGeneration, GCCollectionMode.Forced, true, true);
                GC.WaitForPendingFinalizers();
                EmptyWorkingSet(System.Diagnostics.Process.GetCurrentProcess().Handle);
            }
            catch { }
        }
    }

    sealed class UpdateVisitor : IVisitor
    {
        public void VisitComputer(IComputer computer) { computer.Traverse(this); }

        public void VisitHardware(IHardware hardware)
        {
            hardware.Update();
            foreach(IHardware sub in hardware.SubHardware) sub.Accept(this);
        }

        public void VisitSensor(ISensor sensor) { }
        public void VisitParameter(IParameter parameter) { }
    }
}
