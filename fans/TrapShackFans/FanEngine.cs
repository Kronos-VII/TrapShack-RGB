// TrapShack Fan Control engine: sensors, presets, curves and the safety rules.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
//
// Safety, in order:
//  1. CPU at 95 C or GPU at 88 C or hotter: every fan we control goes to 100 %.
//  2. A temperature we can't read: that fan goes back to the BIOS.
//  3. Never below the fan's floor (20 %, pumps 60 %) unless set to BIOS control.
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
        public string Source = null;                // cpu | gpu | max, null = automatic
        public double Fixed = 50;
        public List<double[]> Curve = null;         // [[temp, percent], ...]
    }

    sealed class Fan
    {
        public string   Id;
        public IControl Control;            // LibreHardwareMonitor fans (motherboard, GPU, USB controllers)
        public bool     External;           // fans the TrapShack service drives (Lian Li wireless)
        public double   ExternalRpm = -1, ExternalPercent = -1, ExternalMin;
        public bool     ExternalPump;
        public ISensor  ControlSensor;
        public ISensor  Rpm;
        public string   HardwareName;
        public string   AutoName;
        public bool     IsGpu;
        public double   Applied = -1;
        public double   Target  = -1;
        public bool     Software;
        public DateTime IdentifyUntil = DateTime.MinValue;
    }

    sealed class FanEngine
    {
        public const double CpuCritical = 95.0;
        public const double GpuCritical = 88.0;
        const double StepUp   = 8.0;    // % per second
        const double StepDown = 2.0;    // % per second: slow, so fans don't hunt

        static readonly Dictionary<string, double[][]> Presets = new Dictionary<string, double[][]>
        {
            { "quiet",       new[] { new[] { 30.0, 20.0 }, new[] { 50.0, 25.0 }, new[] { 65.0, 40.0 }, new[] { 75.0, 60.0 }, new[] { 85.0, 100.0 } } },
            { "balanced",    new[] { new[] { 30.0, 30.0 }, new[] { 50.0, 40.0 }, new[] { 65.0, 60.0 }, new[] { 75.0, 80.0 }, new[] { 85.0, 100.0 } } },
            { "performance", new[] { new[] { 30.0, 45.0 }, new[] { 50.0, 60.0 }, new[] { 65.0, 80.0 }, new[] { 75.0, 100.0 } } },
        };

        readonly object      sync = new object();
        readonly string      configPath;
        readonly Log         log;
        readonly Computer    computer;
        readonly List<Fan>   fans = new List<Fan>();
        readonly UpdateVisitor visitor = new UpdateVisitor();
        readonly ServiceBridge bridge  = new ServiceBridge();

        // First run: the BIOS keeps the fans until a preset is picked
        bool    enabled = false;
        string  preset  = "balanced";
        Dictionary<string, FanSettings> settings = new Dictionary<string, FanSettings>();

        double  cpuTemp = double.NaN, gpuTemp = double.NaN;
        string  cpuName = "", gpuName = "";
        bool    released;
        bool    opened;
        string  error = "";

        public FanEngine(string configPath, Log log)
        {
            this.configPath = configPath;
            this.log        = log;

            computer = new Computer
            {
                IsCpuEnabled         = true,
                IsGpuEnabled         = true,
                IsMotherboardEnabled = true,
                // USB fan controllers LibreHardwareMonitor knows (NZXT Kraken/Grid, Aqua Computer,
                // Razer PWM hub, ...). Lian Li wireless comes through the service bridge instead.
                IsControllerEnabled  = true,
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
                foreach(IHardware top in computer.Hardware)
                foreach(IHardware hardware in new[] { top }.Concat(top.SubHardware))
                {
                    foreach(ISensor sensor in hardware.Sensors)
                    {
                        if(sensor.SensorType != SensorType.Control || sensor.Control == null)
                        {
                            continue;
                        }

                        ISensor rpm = hardware.Sensors.FirstOrDefault(s => s.SensorType == SensorType.Fan && s.Index == sensor.Index)
                                   ?? hardware.Sensors.FirstOrDefault(s => s.SensorType == SensorType.Fan && s.Name == sensor.Name.Replace(" Control", ""));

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

                log.Write($"Found {fans.Count} controllable fan(s): " + string.Join(", ", fans.Select(f => f.HardwareName + " / " + f.AutoName)));

                if(fans.Count == 0 && string.IsNullOrEmpty(error))
                {
                    error = "No controllable fans found. Motherboard fans need the PawnIO driver (Settings in TrapShack RGB can install it).";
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
            int      interval = 1000;
            DateTime nextTrim = DateTime.UtcNow.AddSeconds(20);

            while(!stop.WaitOne(interval))
            {
                try
                {
                    Tick();
                }
                catch(Exception e)
                {
                    log.Write("Tick failed: " + e);
                }

                interval = Busy() ? 1000 : 2000;

                if(DateTime.UtcNow >= nextTrim)
                {
                    Memory.Trim();
                    nextTrim = DateTime.UtcNow.AddMinutes(10);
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

        void Tick()
        {
            if(!opened)
            {
                return;
            }

            computer.Accept(visitor);

            lock(sync)
            {
                if(released)
                {
                    return;
                }

                ReadTemperatures();
                RefreshExternal();

                bool critical = (!double.IsNaN(cpuTemp) && cpuTemp >= CpuCritical) || (!double.IsNaN(gpuTemp) && gpuTemp >= GpuCritical);

                foreach(Fan fan in fans)
                {
                    try
                    {
                        Drive(fan, critical);
                    }
                    catch(Exception e)
                    {
                        log.Write($"{fan.AutoName}: {e.Message}");
                    }
                }
            }
        }

        void Drive(Fan fan, bool critical)
        {
            FanSettings s = SettingsFor(fan);
            double      target;

            if(fan.IdentifyUntil > DateTime.UtcNow)
            {
                Write(fan, 100.0, true);
                return;
            }

            if(!enabled || s.Mode == "auto")
            {
                HandBack(fan);
                return;
            }

            if(critical || preset == "full")
            {
                target = 100.0;
            }
            else if(s.Mode == "fixed")
            {
                target = s.Fixed;
            }
            else
            {
                double temp = SourceTemp(fan, s);

                if(double.IsNaN(temp))
                {
                    // No reading: let the BIOS keep it safe
                    HandBack(fan);
                    return;
                }

                double[][] curve = (s.Mode == "curve" && s.Curve != null && s.Curve.Count >= 2)
                                 ? s.Curve.ToArray()
                                 : Presets.TryGetValue(preset, out double[][] p) ? p : Presets["balanced"];

                target = Evaluate(curve, temp);
            }

            target = Math.Max(target, Floor(fan, s));
            target = Math.Min(target, (!fan.External && fan.Control.MaxSoftwareValue > 0) ? fan.Control.MaxSoftwareValue : 100.0);

            Write(fan, target, critical);
        }

        void Write(Fan fan, double target, bool immediate)
        {
            fan.Target = target;

            double next;

            if(fan.Applied < 0 || immediate)
            {
                next = target;
            }
            else if(target > fan.Applied)
            {
                next = Math.Min(target, fan.Applied + StepUp);
            }
            else
            {
                next = Math.Max(target, fan.Applied - StepDown);
            }

            if(fan.External)
            {
                // Sent every second: the service hands a fan back if we go quiet
                bridge.Set(fan.Id, (int)Math.Round(next));
                fan.Software = true;
            }
            else if(!fan.Software || Math.Abs(next - fan.Applied) >= 0.5)
            {
                fan.Control.SetSoftware((float)Math.Round(next));
                fan.Software = true;
            }

            fan.Applied = next;
        }

        void HandBack(Fan fan)
        {
            if(fan.Software)
            {
                if(fan.External) bridge.Release(fan.Id);
                else             fan.Control.SetDefault();
                fan.Software = false;
            }

            fan.Applied = -1;
            fan.Target  = -1;
        }

        static double Floor(Fan fan, FanSettings s)
        {
            string name = (s.Name ?? fan.AutoName ?? "").ToLowerInvariant();
            bool   pump = fan.ExternalPump || name.Contains("pump") || (name.Contains("aio") && !name.Contains("fan"));
            double floor = pump ? 60.0 : 20.0;

            if(fan.External)
            {
                return Math.Max(floor, fan.ExternalMin);
            }

            // GPU fans: the card's own minimum (many stop below ~30 %)
            if(fan.IsGpu && fan.Control.MinSoftwareValue > floor)
            {
                floor = fan.Control.MinSoftwareValue;
            }

            return floor;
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

        double SourceTemp(Fan fan, FanSettings s)
        {
            string source = s.Source ?? (fan.IsGpu ? "gpu" : "cpu");

            switch(source)
            {
                case "gpu": return gpuTemp;
                case "max":
                    if(double.IsNaN(cpuTemp)) return gpuTemp;
                    if(double.IsNaN(gpuTemp)) return cpuTemp;
                    return Math.Max(cpuTemp, gpuTemp);
                default:    return cpuTemp;
            }
        }

        //--------------------------------------------------------------------//
        // Fans driven through the TrapShack service (Lian Li wireless):      //
        // picked up when they appear, dropped when they go away              //
        //--------------------------------------------------------------------//
        void RefreshExternal()
        {
            JsonArray list = bridge.List();

            if(list == null)
            {
                return;     // service busy: keep what we have for now
            }

            var present = new HashSet<string>();

            foreach(JsonNode node in list)
            {
                if(!(node is JsonObject o) || !(o["id"] is JsonValue idValue) || !idValue.TryGetValue(out string id))
                {
                    continue;
                }

                present.Add(id);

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
        // Temperatures, lightly smoothed so fans don't react to spikes       //
        //--------------------------------------------------------------------//
        void ReadTemperatures()
        {
            double cpu = double.NaN, gpu = double.NaN;

            foreach(IHardware hardware in AllHardware())
            {
                if(hardware.HardwareType == HardwareType.Cpu)
                {
                    double t = PickTemp(hardware, new[] { "Core (Tctl/Tdie)", "CPU Package", "Package", "Tctl", "Tdie", "Core Max" }, out string name);
                    if(!double.IsNaN(t) && (double.IsNaN(cpu) || t > cpu)) { cpu = t; cpuName = hardware.Name; }
                }
                else if(IsGpu(hardware.HardwareType))
                {
                    double t = PickTemp(hardware, new[] { "GPU Core", "GPU Hot Spot" }, out string name);
                    if(!double.IsNaN(t) && (double.IsNaN(gpu) || t > gpu)) { gpu = t; gpuName = hardware.Name; }
                }
            }

            cpuTemp = Smooth(cpuTemp, cpu);
            gpuTemp = Smooth(gpuTemp, gpu);
        }

        static double Smooth(double previous, double current)
        {
            if(double.IsNaN(current)) return double.NaN;
            if(double.IsNaN(previous)) return current;
            // Rising heat is followed quickly, falling heat slowly
            double alpha = current > previous ? 0.6 : 0.25;
            return previous + (current - previous) * alpha;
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

                foreach(Fan fan in fans)
                {
                    try
                    {
                        if(fan.External) { if(fan.Software) bridge.Release(fan.Id); }
                        else             fan.Control.SetDefault();
                    }
                    catch { }
                }

                try { computer.Close(); } catch { }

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
                        ["mode"]     = s.Mode,
                        ["source"]   = s.Source ?? (fan.IsGpu ? "gpu" : "cpu"),
                        ["fixed"]    = s.Fixed,
                        ["curve"]    = curve,
                        ["floor"]    = Floor(fan, s),
                    });
                }

                return new JsonObject
                {
                    ["ok"]        = true,
                    ["ready"]     = opened || !string.IsNullOrEmpty(error),
                    ["enabled"]   = enabled,
                    ["preset"]    = preset,
                    ["cpu"]       = double.IsNaN(cpuTemp) ? (JsonNode)null : Math.Round(cpuTemp, 1),
                    ["gpu"]       = double.IsNaN(gpuTemp) ? (JsonNode)null : Math.Round(gpuTemp, 1),
                    ["cpu_name"]  = cpuName,
                    ["gpu_name"]  = gpuName,
                    ["critical"]  = (!double.IsNaN(cpuTemp) && cpuTemp >= CpuCritical) || (!double.IsNaN(gpuTemp) && gpuTemp >= GpuCritical),
                    ["error"]     = error,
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

                if(command["preset"] is JsonValue p && p.TryGetValue(out string name)
                && (Presets.ContainsKey(name) || name == "full" || name == "custom"))
                {
                    preset  = name;
                    enabled = true;

                    // A preset puts every fan back on the preset curve
                    if(name != "custom")
                    {
                        foreach(FanSettings s in settings.Values)
                        {
                            if(s.Mode != "auto") s.Mode = "preset";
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
                        s.Mode = mode;

                        if(mode == "fixed" || mode == "curve")
                        {
                            preset = "custom";
                        }
                    }

                    if(f["source"] is JsonValue src && src.TryGetValue(out string source) && (source == "cpu" || source == "gpu" || source == "max"))
                    {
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
            try
            {
                string path = File.Exists(configPath) ? configPath : (File.Exists(configPath + ".bak") ? configPath + ".bak" : null);

                if(path == null)
                {
                    return;
                }

                if(!(JsonNode.Parse(File.ReadAllText(path)) is JsonObject root))
                {
                    return;
                }

                if(root["enabled"] is JsonValue e && e.TryGetValue(out bool on)) enabled = on;
                if(root["preset"]  is JsonValue p && p.TryGetValue(out string name)) preset = name;

                if(root["fans"] is JsonObject list)
                {
                    foreach(KeyValuePair<string, JsonNode> entry in list)
                    {
                        if(!(entry.Value is JsonObject f)) continue;

                        var s = new FanSettings();
                        if(f["name"]   is JsonValue n  && n.TryGetValue(out string fanName)) s.Name   = fanName;
                        if(f["mode"]   is JsonValue m  && m.TryGetValue(out string mode))    s.Mode   = mode;
                        if(f["source"] is JsonValue sr && sr.TryGetValue(out string source)) s.Source = source;
                        if(f["fixed"]  is JsonValue fx && fx.TryGetValue(out double value))  s.Fixed  = value;
                        if(f["curve"]  is JsonArray c) s.Curve = ParseCurve(c);
                        settings[entry.Key] = s;
                    }
                }
            }
            catch(Exception e)
            {
                log.Write("Could not read fan settings: " + e.Message);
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
                        ["source"] = s.Source,
                        ["fixed"]  = s.Fixed,
                        ["curve"]  = curve,
                    };
                }

                var root = new JsonObject { ["enabled"] = enabled, ["preset"] = preset, ["fans"] = list };
                string text = root.ToJsonString(new System.Text.Json.JsonSerializerOptions { WriteIndented = true });

                // Crash-safe: write aside, keep the previous copy, then swap
                string tmp = configPath + ".tmp";
                File.WriteAllText(tmp, text);

                if(File.Exists(configPath))
                {
                    File.Copy(configPath, configPath + ".bak", true);
                    File.Delete(configPath);
                }

                File.Move(tmp, configPath);
            }
            catch(Exception e)
            {
                log.Write("Could not save fan settings: " + e.Message);
            }
        }
    }

    //------------------------------------------------------------------------//
    // Client for the service's fan bridge (\\.\pipe\TrapShackFanBridge)    //
    //------------------------------------------------------------------------//
    sealed class ServiceBridge
    {
        const string PipeName = "TrapShackFanBridge";

        public JsonArray List()
        {
            JsonObject reply = Call(new JsonObject { ["cmd"] = "list" });
            return reply?["fans"] as JsonArray;
        }

        public void Set(string id, int percent)
        {
            Call(new JsonObject { ["cmd"] = "set", ["id"] = id, ["percent"] = percent });
        }

        public void Release(string id)
        {
            Call(new JsonObject { ["cmd"] = "release", ["id"] = id });
        }

        static JsonObject Call(JsonObject request)
        {
            try
            {
                using(var pipe = new System.IO.Pipes.NamedPipeClientStream(".", PipeName, System.IO.Pipes.PipeDirection.InOut))
                {
                    pipe.Connect(300);
                    pipe.ReadMode = System.IO.Pipes.PipeTransmissionMode.Message;

                    byte[] bytes = System.Text.Encoding.UTF8.GetBytes(request.ToJsonString());
                    pipe.Write(bytes, 0, bytes.Length);
                    pipe.Flush();

                    var buffer = new byte[8192];
                    var data   = new MemoryStream();

                    do
                    {
                        int read = pipe.Read(buffer, 0, buffer.Length);
                        if(read <= 0) break;
                        data.Write(buffer, 0, read);
                    }
                    while(!pipe.IsMessageComplete && data.Length < 1024 * 1024);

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
