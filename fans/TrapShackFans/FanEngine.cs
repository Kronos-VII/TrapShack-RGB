// TrapShack Fan Control engine: sensors, presets, curves and the safety rules.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
//
// Safety, in order:
//  1. CPU at 95 C or GPU at 88 C or hotter: every fan we control goes to 100 %.
//  2. A temperature we can't read: that fan goes back to the BIOS.
//  3. Never below the fan's floor (20 %, a VRM fan 30 %, a pump what its cooler
//     is known to allow: 50 % at least) unless set to BIOS control.
//  4. A pump or VRM fan runs only once the user switched it on, and a motherboard
//     plug only once the user said what is on it: it may be a pump.
//  5. A pump that stops, or liquid at 50 C: everything we control goes to 100 %.
//  6. On exit, crash, or the service going away: every fan goes back to the BIOS.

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
        public string Source = null;                // cpu | gpu | max | liquid | vrm, null = automatic
        public string Role = null;                  // fans | radiator | pump | vrm | aio (a whole cooler on one cable), null = not known
        public bool?  On = null;                    // a pump or VRM fan the user switched on
        public double Slowest = 0;                  // the least this pump's maker allows, %, 0 = the usual floor
        public double Level = 0;                    // its quiet speed, found by ear, 0 = the preset's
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
        public bool     ExternalVrm;        // the small fan in a cooler's block
        public bool     Plug;               // a plug anything could be on: only the user knows what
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
        public double   StableSeconds, StallSeconds, StoppedSeconds;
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

    // Degrees, NaN where the PC gives none
    struct Temperatures
    {
        public readonly double Cpu, Gpu, Vrm;

        public Temperatures(double cpu, double gpu, double vrm = double.NaN) { Cpu = cpu; Gpu = gpu; Vrm = vrm; }
    }

    // Finding the quiet speed of a pump or VRM fan by ear: it slows in small
    // steps, never below its floor, until the user says stop or anything warms up
    sealed class Tuning
    {
        public string Id;
        public string State = "running";            // running | lowest | ended
        public string Reason = "";                  // why it ended: kept | stopped | warm | blind | pump | left
        public double Percent = Start, Seconds;

        public const double Start       = 80.0;     // most pumps and small fans gain little above it
        public const double Step        = 5.0;
        public const double StepSeconds = 6.0;
        public const double LowestStays = 45.0;     // seconds to decide in at the slowest speed
        public const double CpuToStart  = 70.0, CpuLimit = 80.0, LiquidLimit = 40.0, VrmLimit = 90.0;

        public bool Active { get { return State != "ended"; } }
        public void End(string reason) { State = "ended"; Reason = reason; }
    }

    sealed class FanEngine
    {
        public const double CpuCritical = 95.0;
        public const double GpuCritical = 88.0;
        public const double LiquidCritical = 50.0, LiquidSafe = 45.0;     // full speed from the first, until below the second
        const double PumpStoppedFor     = 10;   // seconds at 0 RPM
        const double KeepsForSeconds    = 300;  // after an update: what was already run is noted, then the new rules are complete
        const int FailedTicksAllowed  = 3;      // then the fans go back to the BIOS
        const int StallSecondsAllowed = 30;     // a tick this long means a driver hung
        // The driver that reads the motherboard's chips. Installed from the app's Devices page
        static bool HasDriver
        {
            get { using(var key = Microsoft.Win32.Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Services\PawnIO")) return key != null; }
        }
        static string NoCpuTemperature(bool driver)
        {
            return "The CPU temperature can't be read, so fans that depend on it are on automatic. "
                 + (driver ? "Restarting the PC can help." : "Installing the PawnIO driver from the Devices page usually fixes this.");
        }
        static string NoFans(bool driver)
        {
            return "No controllable fans found. "
                 + (driver ? "This motherboard keeps running its fans itself." : "Motherboard fans need the PawnIO driver: install it from the Devices page.");
        }
        const string NoGpuTemperature = "The graphics card temperature can't be read, so fans set to follow it are on automatic. "
                                      + "Set them to follow the CPU or the hotter of the two, or check the graphics driver.";
        const double HoldBand = 2.0;    // % : smaller drops than this are ignored

        // How fast fans speed up and slow down (% per second), per preset.
        // Up is quick enough to stay ahead of heat; down is slow so the
        // change in sound is never noticed and fans don't hunt
        double StepUp(Fan fan)
        {
            if(IsPart(fan)) return PumpStepUp;
            string key = PresetOf(fan);
            return key == "quiet" ? 5.0 : key == "performance" ? 15.0 : 8.0;
        }

        double StepDown(Fan fan)
        {
            if(IsPart(fan)) return PumpStepDown;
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
        const double PumpStepUp       = 3.0;    // % a second, for a VRM fan too
        const double PumpStepDown     = 1.0;
        const double PumpLevelStep    = 5.0;    // % : between two speeds above the preset's
        const double LiquidHysteresis = 1.0;    // degrees, and the liquid has no spikes to smooth

        // The small fan over the VRMs. They run hot by design (rated for 105 C and
        // more) and warm up slowly, so it can stay near its floor for most work:
        // it is the fan people hear first. First on the VRMs' own temperature,
        // then, for boards that don't report one, on a slow average of the CPU's
        static readonly Dictionary<string, double[][]> VrmPresets = new Dictionary<string, double[][]>
        {
            { "quiet",       new[] { new[] { 50.0, 30.0 }, new[] { 65.0, 35.0 }, new[] { 80.0, 55.0 }, new[] { 95.0, 100.0 } } },
            { "balanced",    new[] { new[] { 50.0, 30.0 }, new[] { 60.0, 40.0 }, new[] { 75.0, 60.0 }, new[] { 90.0, 100.0 } } },
            { "performance", new[] { new[] { 45.0, 40.0 }, new[] { 60.0, 60.0 }, new[] { 75.0, 80.0 }, new[] { 85.0, 100.0 } } },
        };

        static readonly Dictionary<string, double[][]> VrmByCpuPresets = new Dictionary<string, double[][]>
        {
            { "quiet",       new[] { new[] { 55.0, 30.0 }, new[] { 75.0, 40.0 }, new[] { 85.0, 65.0 }, new[] { 95.0, 100.0 } } },
            { "balanced",    new[] { new[] { 50.0, 30.0 }, new[] { 70.0, 45.0 }, new[] { 80.0, 65.0 }, new[] { 90.0, 100.0 } } },
            { "performance", new[] { new[] { 45.0, 40.0 }, new[] { 65.0, 60.0 }, new[] { 80.0, 85.0 }, new[] { 90.0, 100.0 } } },
        };
        const double CpuHeatSeconds = 45.0;     // how slowly the CPU's heat reaches the VRMs, near enough

        // The least a pump on a motherboard plug may be set to, by what the user
        // says it is. Arctic publishes its pump's speed from 0 to 100 %. Of the
        // others whose maker allows it, 60 % is the highest minimum known. A pump
        // nobody can vouch for stays at full speed: some take no speed control
        static readonly Dictionary<string, double> CoolerFloors = new Dictionary<string, double>
        {
            { "arctic", 50.0 }, { "adjustable", 60.0 }, { "unknown", 100.0 },
        };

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
        readonly DayOfReadings day = new DayOfReadings();
        readonly Sensors sensors = new Sensors();                    // every reading, only shown
        List<Part> measured = new List<Part>();                      // of the hardware, this tick
        volatile List<Part> drives = new List<Part>();
        DateTime sensorsAsked = DateTime.MinValue, drivesRead = DateTime.MinValue;
        int     drivesBusy;
        double  cpuTemp = double.NaN, gpuTemp = double.NaN;          // as measured: safety uses these
        double  cpuControl = double.NaN, gpuControl = double.NaN;    // spike-free: fan curves use these
        double  liquidTemp = double.NaN, liquidControl = double.NaN; // an AIO's liquid, from the service
        double  vrmTemp    = double.NaN, vrmControl    = double.NaN; // the motherboard's, where it reports it
        double  cpuHeat    = double.NaN;                             // the CPU's temperature, averaged over a while
        bool    liquidHot;
        string  stoppedPump = "";
        bool    keeping, ranBefore;                                  // see KeepWhatRan
        Tuning  tuning;
        double  clock;                                               // seconds of control time
        readonly Queue<KeyValuePair<double, double>> cpuWindow = new Queue<KeyValuePair<double, double>>();
        readonly Queue<KeyValuePair<double, double>> gpuWindow = new Queue<KeyValuePair<double, double>>();
        readonly Queue<KeyValuePair<double, double>> liquidWindow = new Queue<KeyValuePair<double, double>>();
        readonly Queue<KeyValuePair<double, double>> vrmWindow = new Queue<KeyValuePair<double, double>>();
        DateTime lastWall = DateTime.MinValue;
        string  cpuName = "", gpuName = "";
        bool    released;
        bool    opened;
        int     failedTicks;
        long    ticksDone;
        string  error = "";

        // Where the CPU and graphics card temperatures come from (the self-test feeds its own)
        Func<Temperatures> readTemperatures;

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
                ForgetValues(computer);

                log.Write($"Found {fans.Count} controllable fan(s): " + string.Join(", ", fans.Select(f => f.HardwareName + " / " + f.AutoName)));

                if(fans.Count == 0 && string.IsNullOrEmpty(error))
                {
                    error = NoFans(HasDriver);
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
                        ForgetValues(controllers);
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

        // The library keeps a day of every value of every sensor by itself.
        // Nobody reads those, and they add up to a lot of memory
        static void ForgetValues(Computer source)
        {
            foreach(IHardware top in source.Hardware)
            foreach(IHardware hardware in new[] { top }.Concat(top.SubHardware))
            foreach(ISensor sensor in hardware.Sensors)
            {
                sensor.ValuesTimeWindow = TimeSpan.Zero;
                sensor.ClearValues();
            }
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
                        // A cooler with a USB cable names its own pump
                        Plug          = !isGpu && !(source == controllers && IsPumpName(sensor.Name)),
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
            Temperatures                 temperatures = readTemperatures();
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

                cpuTemp = temperatures.Cpu;
                gpuTemp = temperatures.Gpu;
                vrmTemp = temperatures.Vrm;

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
                Remember();
                sensors.Keep(Parts());

                sets     = new List<KeyValuePair<string, int>>(pendingSets);
                releases = new List<string>(pendingReleases);
                pendingSets.Clear();
                pendingReleases.Clear();
            }

            ReadDrives();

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
        // Every reading, for whoever looks at them. Caller holds sync        //
        //--------------------------------------------------------------------//
        List<Part> Parts()
        {
            var    memory = new Part { Kind = "memory", Name = "Memory" };
            double load   = Memory.Load(), used = Memory.UsedGb();
            if(!double.IsNaN(load)) memory.Readings.Add(new Reading { Name = "Load", Unit = "%", Value = load });
            if(!double.IsNaN(used)) memory.Readings.Add(new Reading { Name = "In Use", Unit = "GB", Value = used });

            var cooling = new Part { Kind = "cooling", Name = "Cooling" };
            if(!double.IsNaN(liquidTemp)) cooling.Readings.Add(new Reading { Name = "Liquid", Unit = "C", Heat = "liquid", Value = liquidTemp });

            foreach(Fan fan in fans.Where(f => f.External || (f.EverSpun && f.Rpm != null && f.Rpm.Value.HasValue)))
            {
                // Two fans may have been given the same name
                string name = SettingsFor(fan).Name ?? fan.AutoName, called = name;
                for(int i = 2; cooling.Readings.Any(r => r.Name == called); i++) called = name + " " + i;
                cooling.Readings.Add(new Reading { Name = called, Unit = "RPM", Value = fan.External ? fan.ExternalRpm : fan.Rpm.Value.Value });
            }

            return Sensors.InOrder(measured.Concat(new[] { memory, cooling }.Where(p => p.Readings.Count > 0)).Concat(drives));
        }

        // Only while somebody looks, and never on the thread that drives the
        // fans: a failing drive can take its time to answer
        void ReadDrives()
        {
            bool wanted;
            lock(sync) wanted = (DateTime.UtcNow - sensorsAsked).TotalSeconds < 15 && (DateTime.UtcNow - drivesRead).TotalSeconds >= 10;

            if(!wanted || Interlocked.Exchange(ref drivesBusy, 1) == 1)
            {
                return;
            }

            drivesRead = DateTime.UtcNow;
            ThreadPool.QueueUserWorkItem(_ =>
            {
                try                { drives = Drives.Read(); }
                catch(Exception e) { log.Write("Drive temperatures: " + e.Message); }
                finally            { Interlocked.Exchange(ref drivesBusy, 0); }
            });
        }

        // Unlike Status this doesn't make the engine read faster
        public JsonObject AllSensors(bool restart)
        {
            lock(sync)
            {
                sensorsAsked = DateTime.UtcNow;
                if(restart) sensors.Restart();
                return sensors.Answer();
            }
        }

        // The first processor's or graphics card's
        JsonNode PowerOf(string kind)
        {
            Reading power = measured.Where(p => p.Kind == kind).SelectMany(p => p.Readings).Where(r => r.Name == "Power").OrderByDescending(r => r.Value).FirstOrDefault();
            return power == null ? null : (JsonNode)Math.Round(power.Value);
        }

        //--------------------------------------------------------------------//
        // For the app's charts, so they also show what happened while it was //
        // closed. Caller holds sync.                                         //
        //--------------------------------------------------------------------//
        void Remember()
        {
            double Average(Func<Fan, bool> which)
            {
                return fans.Where(which).Select(CurrentRpm).Where(rpm => !double.IsNaN(rpm)).DefaultIfEmpty(double.NaN).Average();
            }

            day.Add(DateTimeOffset.UtcNow.ToUnixTimeMilliseconds(), new[]
            {
                cpuTemp, gpuTemp, liquidTemp, vrmTemp, cpuLoad, gpuLoad, Memory.Load(),
                Average(f => !f.IsGpu && !IsPart(f)), Average(f => RoleOf(f) == "pump" || RoleOf(f) == "aio"),
            });
        }

        public string History()
        {
            lock(sync)
            {
                return new JsonObject { ["ok"] = true, ["day"] = day.List() }.ToJsonString();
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
                fan.StoppedSeconds = 0;
                fan.LastApplied   = -1;
                fan.SmoothRpm     = double.NaN;
                fan.ClearSync();
            }

            cpuWindow.Clear();
            gpuWindow.Clear();
            liquidWindow.Clear();
            vrmWindow.Clear();
            cpuControl    = double.NaN;
            gpuControl    = double.NaN;
            liquidControl = double.NaN;
            vrmControl    = double.NaN;
            cpuHeat       = double.NaN;
            lastTick   = DateTime.MinValue;
            if(tuning != null && tuning.Active) tuning.End("stopped");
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
            vrmControl    = Settle(vrmWindow, vrmControl, vrmTemp, dt, Hysteresis);
            cpuHeat       = double.IsNaN(cpuControl) || double.IsNaN(cpuHeat) ? cpuControl : cpuHeat + (cpuControl - cpuHeat) * (1.0 - Math.Exp(-dt / CpuHeatSeconds));

            KeepWhatRan();

            foreach(Fan fan in fans) { Learn(fan, dt); }

            liquidHot   = !double.IsNaN(liquidTemp) && liquidTemp >= (liquidHot ? LiquidSafe : LiquidCritical);
            stoppedPump = StoppedPump(dt);
            bool critical = (!double.IsNaN(cpuTemp) && cpuTemp >= CpuCritical) || (!double.IsNaN(gpuTemp) && gpuTemp >= GpuCritical)
                         || liquidHot || stoppedPump.Length > 0;

            Tune(critical, dt);

            foreach(Fan fan in fans)
            {
                try
                {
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

        sealed class SimSensor : ISensor
        {
            public float Reading;

            public string       Name       { get; set; }
            public float?       Value      { get { return Reading; } }
            public IControl     Control    { get { return null; } }
            public IHardware    Hardware   { get { return null; } }
            public Identifier   Identifier { get { return new Identifier("sim"); } }
            public int          Index      { get { return 0; } }
            public bool         IsDefaultHidden { get { return false; } }
            public float?       Max        { get { return Reading; } }
            public float?       Min        { get { return Reading; } }
            public IReadOnlyList<IParameter> Parameters { get { return new IParameter[0]; } }
            public SensorType   SensorType { get; set; } = SensorType.Fan;
            public IEnumerable<SensorValue> Values { get { return new SensorValue[0]; } }
            public TimeSpan     ValuesTimeWindow { get; set; }

            public void ResetMin()    { }
            public void ResetMax()    { }
            public void ClearValues() { }
            public void Accept(IVisitor visitor)   { }
            public void Traverse(IVisitor visitor) { }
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

            check(NoFans(false).Contains("install it") && NoCpuTemperature(false).Contains("Installing")
                  && !NoFans(true).Contains("driver") && !NoCpuTemperature(true).Contains("driver"), "the driver is only asked for where it is missing");

            string busyPath = config + ".log";
            var    busy     = new Log(busyPath);
            for(int i = 0; i < 700; i++) busy.Write(new string('x', 1024));
            check(File.Exists(busyPath + ".old") && new FileInfo(busyPath).Length < 512 * 1024, "a log that keeps being written starts over");
            File.Delete(busyPath);
            File.Delete(busyPath + ".old");

            // What is shown of every sensor
            {
                Func<SensorType, string, float, ISensor> has = (type, name, value) => new SimSensor { SensorType = type, Name = name, Reading = value };
                Func<Part, string, double> of = (part, name) => part?.Readings.FirstOrDefault(r => r.Name == name)?.Value ?? double.NaN;

                Part amd = Sensors.Of(HardwareType.Cpu, "Ryzen", new[] { has(SensorType.Temperature, "Core (Tctl/Tdie)", 52), has(SensorType.Temperature, "CCD1 (Tdie)", 48), has(SensorType.Load, "CPU Total", 0),
                    has(SensorType.Clock, "Core #1", 4700), has(SensorType.Clock, "Core #2", 5225), has(SensorType.Clock, "Bus Speed", 9999), has(SensorType.Power, "Package", 88), has(SensorType.Voltage, "Core", 1.2f) });
                check(of(amd, "Temperature") == 52 && of(amd, "Hottest Core") == 48 && of(amd, "Fastest Core") == 5225 && of(amd, "Power") == 88 && of(amd, "Load") == 0 && amd.Readings.Count == 5, "a processor shows its few readings");

                Part card = Sensors.Of(HardwareType.GpuNvidia, "RTX", new[] { has(SensorType.Temperature, "GPU Core", 61), has(SensorType.Temperature, "GPU Hot Spot", 255), has(SensorType.SmallData, "GPU Memory Used", 2048), has(SensorType.Load, "GPU Core", float.NaN) });
                check(of(card, "Temperature") == 61 && of(card, "Memory Used") == 2 && card.Readings.Count == 2, "a sensor that isn't there or says nonsense is left out");

                Part built = Sensors.Of(HardwareType.GpuAmd, "Radeon", new[] { has(SensorType.Temperature, "GPU Core", 44), has(SensorType.SmallData, "GPU Memory Used", 300) });
                Part chip  = Sensors.Of(HardwareType.SuperIO, "Nuvoton", new[] { has(SensorType.Temperature, "VRM MOS", 55), has(SensorType.Temperature, "Temperature #4", 30), has(SensorType.Temperature, "T Sensor", -40), has(SensorType.Temperature, "CPU", 60) });
                Part other = Sensors.Of(HardwareType.EmbeddedController, "EC", new[] { has(SensorType.Temperature, "VRM", 54), has(SensorType.Temperature, "Chipset", 58) });
                List<Part> order = Sensors.InOrder(new[] { chip, built, other, null, card, amd });
                check(string.Join(",", order.Select(p => p.Name)) == "Ryzen,RTX,Radeon,Motherboard" && string.Join(",", order[3].Readings.Select(r => r.Name)) == "VRM,Chipset", "parts in order, the board's chips as one");
                check(Sensors.Of(HardwareType.SuperIO, "Bare", new ISensor[0]) == null, "a part without readings isn't shown");

                var    all  = new Sensors();
                Func<double, double, List<Part>> two = (x, y) => new[] { x, y }.Select(t => new Part { Kind = "drive", Name = "Same", Readings = { new Reading { Name = "Temperature", Unit = "C", Value = t } } }).ToList();
                all.Keep(two(40, 60)); all.Keep(two(50, 55)); all.Keep(two(45, 58));
                JsonArray said = all.Answer()["parts"].AsArray();
                Func<int, string, double> at = (i, what) => (double)said[i]["readings"][0][what];
                check(at(0, "low") == 40 && at(0, "high") == 50 && at(0, "value") == 45 && at(1, "low") == 55 && at(1, "high") == 60, "lowest and highest of each, also of two alike");
                all.Restart();
                said = all.Answer()["parts"].AsArray();
                check(at(0, "low") == 45 && at(0, "high") == 45, "and they start over when asked");

                var heat = new byte[40];
                heat[12] = 1; heat[26] = 47;
                check(Drives.Warmest(heat) == 47 && Drives.Warmest(new byte[40]) == null && Drives.Warmest(new byte[12]) == null, "a drive's temperature, or none");
                check(Drives.Called(null) == "Drive" && Drives.Called(new byte[8]) == "Drive", "a drive without a name");
                foreach(Part drive in Drives.Read()) Console.WriteLine("     " + drive.Name + " " + drive.Readings[0].Value + " C");
            }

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
            check(!pump.Fan.Software, "fan control leaves a pump alone until it is switched on itself");
            engine.Apply(cmd("{\"fan\":{\"id\":\"p\",\"on\":true,\"preset\":\"quiet\"}}"));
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
            check(sims.Where(x => x != pump).All(x => x.Fan.Applied < 0 && !x.Fan.Software), "turning fan control off hands every fan back");
            check(pump.Fan.Software, "a pump has its own switch");
            engine.Apply(cmd("{\"fan\":{\"id\":\"p\",\"on\":false}}"));
            run(1, 60, 40);
            check(!pump.Fan.Software, "which hands it back too");

            // Readings that keep failing: the BIOS gets the fans until they work again
            engine.Apply(cmd("{\"preset\":\"balanced\"}"));
            engine.readTemperatures = () => new Temperatures(60, 40);
            engine.TryTick();
            check(a.Fan.Software, "a working engine drives the fans");
            engine.readTemperatures = () => { throw new InvalidOperationException("sensor gone"); };
            engine.TryTick();
            check(a.Fan.Software, "one failed reading changes nothing");
            for(int i = 0; i < 4; i++) engine.TryTick();
            check(sims.All(x => !x.Fan.Software && x.Fan.Applied < 0), "readings that keep failing hand every fan back");
            engine.readTemperatures = () => new Temperatures(60, 40);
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
            SelfTestPlugs(log, check);
            DayOfReadings.SelfTest(check);
            check(((JsonNode.Parse(engine.History()) as JsonObject)?["day"] as JsonArray)?.Count > 0, "the readings of the day are there to ask for");

            check(Program.SelfTestPipe(engine, log), "a program that connects and says nothing can't block the others");

            cleanup();

            Console.WriteLine(failures == 0 ? "All fan control self-tests passed" : $"{failures} self-test(s) failed");
            return failures == 0 ? 0 : 1;
        }

        //--------------------------------------------------------------------//
        // Motherboard plugs that may be anything: an Arctic cooler on three, //
        // case fans on one                                                   //
        //--------------------------------------------------------------------//
        static void SelfTestPlugs(Log log, Action<bool, string> check)
        {
            string config = Path.Combine(Path.GetTempPath(), "trapshack-fans-selftest-" + Guid.NewGuid().ToString("N") + ".json");
            Func<string, JsonObject> cmd = text => JsonNode.Parse(text) as JsonObject;

            Func<FanEngine> start = () =>
            {
                var made = new FanEngine(config, log) { opened = true, testSeconds = 1.0 };
                made.bridge.Offline = true;
                foreach(string id in new[] { "one", "two", "three", "four" })
                    made.fans.Add(new Fan { Id = id, Plug = true, Control = new SimControl(), HardwareName = "Simulated", AutoName = "Fan #" + id });
                return made;
            };
            FanEngine engine = start();
            Func<string, Fan>    fan  = id => engine.fans.First(f => f.Id == id);
            Func<string, double> sent = id => ((SimControl)fan(id).Control).Percent;
            Action<int, double, double, double> run = (seconds, cpu, liquid, vrm) =>
            {
                for(int i = 0; i < seconds; i++)
                {
                    lock(engine.sync)
                    {
                        engine.cpuTemp    = cpu;
                        engine.gpuTemp    = 40;
                        engine.liquidTemp = liquid;
                        engine.vrmTemp    = vrm;
                        engine.Step();
                    }
                }
            };
            Action<string> set  = text => engine.Apply(cmd("{\"fan\":" + text + "}"));
            const double   none = double.NaN;

            // Nothing is run before the user says what it is
            engine.Apply(cmd("{\"preset\":\"quiet\"}"));
            run(30, 50, none, none);
            check(engine.fans.All(f => !f.Software && sent(f.Id) < 0), "a plug nobody named stays with the motherboard, with fan control on");
            engine.Identify("one");
            run(1, 50, none, none);
            check(sent("one") == 100, "finding out what is on it only ever speeds it up");
            fan("one").IdentifyUntil = DateTime.MinValue;
            run(1, 50, none, none);
            check(sent("one") < 0, "and gives it straight back");

            set("{\"id\":\"one\",\"role\":\"fans\"}");
            set("{\"id\":\"two\",\"role\":\"pump\"}");
            set("{\"id\":\"three\",\"role\":\"vrm\"}");
            run(30, 50, none, none);
            check(sent("one") > 20 && sent("one") < 35, $"case fans run once named (got {sent("one"):0}%)");
            check(sent("two") < 0 && sent("three") < 0, "a pump and a VRM fan wait for their switch");

            fan("four").AutoName = "AIO Pump";
            set("{\"id\":\"four\",\"on\":true}");
            run(5, 50, none, none);
            check(sent("four") < 0, "a plug the board calls a pump is only a hint: what cooler it is comes first");

            // Pumps, by what is known about them
            set("{\"id\":\"two\",\"on\":true}");
            set("{\"id\":\"two\",\"mode\":\"fixed\",\"fixed\":20}");
            run(60, 50, none, none);
            check(sent("two") == 100, $"a pump nobody can vouch for only runs at full speed (got {sent("two"):0}%)");
            set("{\"id\":\"two\",\"role\":\"pump\",\"cooler\":\"nonsense\"}");
            check(engine.settings["two"].Slowest == 100, "also when the cooler's name means nothing");
            set("{\"id\":\"two\",\"role\":\"pump\",\"cooler\":\"adjustable\"}");
            set("{\"id\":\"two\",\"mode\":\"fixed\",\"fixed\":20}");
            run(60, 50, none, none);
            check(sent("two") == 60, $"one its maker lets you slow stops at 60% (got {sent("two"):0}%)");
            set("{\"id\":\"two\",\"role\":\"pump\",\"cooler\":\"arctic\"}");
            set("{\"id\":\"two\",\"mode\":\"curve\",\"curve\":[[20,0],[90,10]]}");
            run(60, 50, none, none);
            check(sent("two") == 50, $"an Arctic pump at 50%, whatever curve is drawn (got {sent("two"):0}%)");
            check(engine.preset == "quiet", "a pump's own curve leaves the fans on their preset");
            set("{\"id\":\"two\",\"role\":\"pump\",\"cooler\":\"unknown\"}");
            run(1, 50, none, none);
            check(sent("two") == 100, $"told it is a pump that may not be slowed, it is at full speed at once (got {sent("two"):0}%)");
            set("{\"id\":\"two\",\"role\":\"pump\",\"cooler\":\"arctic\"}");
            set("{\"id\":\"two\",\"preset\":\"balanced\"}");
            run(60, none, none, none);
            check(sent("two") < 0, "with no temperature at all a pump goes back to the motherboard");

            // The VRM fan
            set("{\"id\":\"three\",\"on\":true}");
            run(200, 50, none, none);
            double calm = sent("three"), most = 0;
            for(int i = 0; i < 10; i++) { run(4, 80, none, none); most = Math.Max(most, sent("three")); run(8, 50, none, none); most = Math.Max(most, sent("three")); }
            check(calm == 30 && most <= 34, $"CPU spikes don't rev the VRM fan ({calm:0}% -> {most:0}%)");
            run(300, 80, none, none);
            check(sent("three") > 55, $"lasting heat does (got {sent("three"):0}%)");
            run(300, 80, none, 45);
            check(sent("three") <= 32, $"a board that reports cool VRMs keeps it slow, whatever the CPU (got {sent("three"):0}%)");
            run(120, 60, none, 92);
            check(sent("three") == 100, $"hot VRMs bring it to full (got {sent("three"):0}%)");
            check(engine.Status()["fans"][2]["source"].ToString() == "vrm", "and the app is told what it follows");
            run(300, 80, none, none);
            check(sent("three") > 55, $"with that reading gone it follows the CPU again (got {sent("three"):0}%)");
            set("{\"id\":\"three\",\"mode\":\"fixed\",\"fixed\":5}");
            run(120, 50, none, none);
            check(sent("three") == 30, "never below 30%");
            engine.Apply(cmd("{\"sync_rpm\":true}"));
            run(5, 50, none, none);
            check(double.IsNaN(fan("three").SyncTargetRpm), "and never speed-matched to the case fans");

            // A whole cooler on one cable: the pump's floor, and more as its radiator needs it
            set("{\"id\":\"four\",\"role\":\"aio\",\"cooler\":\"arctic\"}");
            set("{\"id\":\"four\",\"on\":true,\"preset\":\"quiet\"}");
            run(60, 45, none, none);
            double idle = sent("four");
            run(90, 85, none, none);
            check(idle == 50 && sent("four") > 70, $"a cooler on one cable never slows its pump, and cools harder when hot ({idle:0}% -> {sent("four"):0}%)");

            // Finding a quiet speed by ear
            Func<string, double, double, double> keep = (id, cpu, liquid) =>
            {
                engine.FindQuiet(id, "start");
                for(int i = 0; i < 120 && sent(id) != 55; i++) { engine.Status(); run(1, cpu, liquid, none); }
                engine.FindQuiet(id, "keep");
                run(60, cpu, liquid, none);
                return sent(id);
            };
            set("{\"id\":\"four\",\"preset\":\"performance\"}");
            run(120, 60, none, none);
            double loud = sent("four"), kept = keep("four", 60, none);
            check(loud > 58 && kept == 55, $"a cooler on one cable stays at the speed the user picked ({loud:0}% -> {kept:0}%)");
            run(90, 88, none, none);
            check(sent("four") > 85, $"and still cools harder when hot (got {sent("four"):0}%)");
            set("{\"id\":\"two\",\"preset\":\"performance\"}");
            run(120, 50, none, none);
            double lowest = 100;
            engine.FindQuiet("two", "start");
            for(int i = 0; i < 25; i++) { engine.Status(); run(1, 50, none, none); lowest = Math.Min(lowest, sent("two")); }
            check(engine.tuning.State == "running" && lowest < 80 && lowest > 50, $"it slows step by step (now {lowest:0}%)");
            double heard = sent("two");
            engine.FindQuiet("two", "keep");
            run(30, 50, none, none);
            check(engine.settings["two"].Level == heard && sent("two") == heard, $"the speed the user picked is kept ({heard:0}%)");
            engine.FindQuiet("two", "start");
            for(int i = 0; i < 100; i++) { engine.Status(); run(1, 50, none, none); lowest = Math.Min(lowest, sent("two")); }
            check(lowest == 50, $"it never goes below the floor (got {lowest:0}%)");
            for(int i = 0; i < 60; i++) { engine.Status(); run(1, 50, none, none); }
            check(!engine.tuning.Active && sent("two") == heard, $"left alone it ends by itself, back as it was (got {sent("two"):0}%)");
            engine.FindQuiet("two", "start");
            engine.Status();
            run(5, 81, none, none);
            check(engine.tuning.Reason == "warm", "a warm CPU ends it");
            run(60, 50, none, none);
            engine.FindQuiet("two", "start");
            engine.lastWatched = DateTime.UtcNow.AddSeconds(-10);
            run(1, 50, none, none);
            check(engine.tuning.Reason == "left", "and so does closing the app");
            engine.FindQuiet("one", "start");
            check(engine.tuning.Id == "two", "it is only for pumps and VRM fans");

            // A pump that stops
            var tach = new SimSensor { Name = "Pump", Reading = 1500 };
            fan("two").Rpm = tach;
            run(5, 50, none, none);
            tach.Reading = 0;
            run(5, 50, none, none);
            check(sent("one") < 100, "a pump that reads 0 for a moment changes nothing");
            run(10, 50, none, none);
            check(engine.fans.All(f => sent(f.Id) == 100) && engine.Status()["pump_stopped"].ToString().Length > 0, "one that stopped brings everything to full, and the app is told");
            tach.Reading = 1500;
            run(200, 50, none, none);
            check(sent("one") < 40, "until it spins again");

            // Kept, and off again by its switch
            lock(engine.sync) { engine.SaveConfig(); }
            var again = new FanEngine(config, log);
            check(again.settings["two"].Role == "pump" && again.settings["two"].On == true && again.settings["two"].Slowest == 50 && again.settings["two"].Level == heard && !again.keeping,
                  "what is on each plug is kept after a restart");
            set("{\"id\":\"two\",\"on\":false}");
            run(1, 50, none, none);
            check(sent("two") < 0, "switched off, the pump goes back to the motherboard");

            // Settings from before there was a switch: what ran runs on, new things wait
            File.WriteAllText(config, "{\"enabled\":true,\"preset\":\"quiet\",\"fans\":{\"two\":{\"name\":\"Pump\",\"mode\":\"preset\"},\"four\":{\"mode\":\"auto\"}}}");
            engine = start();
            run(60, 50, none, none);
            check(sent("one") > 20 && sent("one") < 35 && sent("two") == 50, $"an update changes nothing for a PC already set up (fan {sent("one"):0}%, pump {sent("two"):0}%)");
            check(sent("four") < 0, "nor for what was left to the motherboard");
            run(300, 50, none, none);
            engine.fans.Add(new Fan { Id = "five", Plug = true, Control = new SimControl(), HardwareName = "Simulated", AutoName = "Fan #five" });
            run(30, 50, none, none);
            check(sent("five") < 0 && !engine.keeping, "and something plugged in later waits to be named");
            set("{\"id\":\"one\",\"role\":\"pump\",\"cooler\":\"arctic\"}");
            run(60, 50, none, none);
            check(sent("one") == 60, $"a pump that had been taken for a fan is run as a pump at once (got {sent("one"):0}%)");

            // The other way round: fan control was off, so nothing is taken over
            File.WriteAllText(config, "{\"enabled\":false,\"preset\":\"quiet\",\"fans\":{}}");
            engine = start();
            run(30, 50, none, none);
            engine.Apply(cmd("{\"preset\":\"quiet\"}"));
            run(5, 50, none, none);
            check(sent("one") < 0, "a PC whose motherboard ran the fans before the update gets the new rules at once");
            engine.fans.Add(new Fan { Id = "block", ExternalVrm = true, OwnSwitch = true, Control = new SimControl(), HardwareName = "Simulated", AutoName = "VRM Fan" });
            run(60, 50, 38, none);
            check(sent("block") > 60, $"a cooler's VRM fan that ran before keeps the liquid's curve (got {sent("block"):0}%)");
            kept = keep("block", 50, 31);
            check(kept == 55, $"and stays at the quiet speed the user picks (got {kept:0}%)");
            run(60, 50, 45, none);
            check(sent("block") == 100, $"until the liquid is hot (got {sent("block"):0}%)");
            run(330, 50, none, none);
            check(!engine.keeping, "the new rules are complete a few minutes after an update");

            foreach(string leftover in new[] { config, config + ".bak" }) File.Delete(leftover);
        }

        //--------------------------------------------------------------------//
        // An AIO the service drives: its pump and VRM fan, radiator fans     //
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
                  + "{\"id\":\"aio:fan\",\"name\":\"VRM Fan\",\"rpm\":1500,\"min\":30,\"vrm\":true,\"own_switch\":true" + reading + "},"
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

            // Running its screen is not running its pump: each has a switch, off at first
            run(30, 50, 30);
            check(engine.fans.All(f => !f.Software), "a cooler whose screen is on keeps running its own pump and VRM fan");
            engine.Apply(cmd("{\"preset\":\"balanced\"}"));
            run(30, 50, 30);
            check(fan("case").Software && !fan("aio:pump").Software && !fan("aio:fan").Software, "with fan control on too");
            run(3, 50, 51);
            check(fan("aio:pump").Applied == 100 && fan("aio:fan").Applied == 100 && !fan("hub:pump").Software, "but liquid at 50 degrees brings both to full: its own program is paused");
            run(3, 50, 47);
            check(fan("aio:pump").Applied == 100, "until it has cooled");
            run(3, 50, 40);
            check(!fan("aio:pump").Software, "then they are given back");
            engine.Apply(cmd("{\"enabled\":false}"));
            foreach(string id in new[] { "aio:pump", "aio:fan" }) engine.Apply(cmd("{\"fan\":{\"id\":\"" + id + "\",\"on\":true}}"));
            run(60, 50, 30);
            check(fan("aio:pump").Applied == 60 && fan("aio:fan").Software, $"switched on they run on Balanced with fan control off (pump {fan("aio:pump").Applied:0}%)");
            check(!fan("case").Software && !fan("rad").Software && !fan("hub:pump").Software, "and nothing else is touched");

            // Its own preset, whatever the case fans are on
            engine.Apply(cmd("{\"preset\":\"balanced\"}"));
            foreach(string id in new[] { "aio:pump", "aio:fan" }) engine.Apply(cmd("{\"fan\":{\"id\":\"" + id + "\",\"preset\":\"quiet\"}}"));
            run(60, 50, 30);
            check(fan("aio:pump").Applied == 50 && fan("aio:fan").Applied < 33, $"a cooler on Quiet (pump {fan("aio:pump").Applied:0}%, VRM fan {fan("aio:fan").Applied:0}%)");
            check(engine.preset == "balanced" && fan("case").Applied > 34, "leaves the case fans on Balanced");
            engine.SaveConfig();
            check(new FanEngine(config, log).settings["aio:pump"].Preset == "quiet", "a cooler's own preset is kept after a restart");
            engine.Apply(cmd("{\"preset\":\"performance\"}"));
            run(60, 50, 30);
            check(fan("aio:pump").Applied == 50 && fan("case").Applied > 45, $"a preset for the fans leaves the cooler on its own (pump {fan("aio:pump").Applied:0}%)");
            engine.Apply(cmd("{\"preset\":\"balanced\"}"));
            foreach(string id in new[] { "aio:pump", "aio:fan" }) engine.Apply(cmd("{\"fan\":{\"id\":\"" + id + "\",\"preset\":\"balanced\"}}"));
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
            check(fan("rad").Applied > 60, $"the radiator fans speed up with the liquid ({fan("rad").Applied:0}%)");
            check(fan("aio:fan").Applied > 40 && fan("aio:fan").Applied < 65, $"the VRM fan with the CPU's heat, gently ({fan("aio:fan").Applied:0}%)");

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
        // Settings from before pumps and VRM fans had a switch: whatever ran //
        // then runs on as it did, so an update never changes anyone's        //
        // cooling. Only for a while after the start, as coolers take a       //
        // moment to appear; anything new after that starts switched off      //
        //--------------------------------------------------------------------//
        void KeepWhatRan()
        {
            if(!keeping)
            {
                return;
            }

            foreach(Fan fan in fans)
            {
                FanSettings s    = SettingsFor(fan);
                bool        part = IsPart(fan);

                if(s.On != null || s.Mode == "auto" || !(ranBefore || fan.OwnSwitch) || !(part || (fan.Plug && s.Role == null)))
                {
                    continue;
                }

                s.On  = true;
                dirty = true;

                if(part && s.Preset == null)
                {
                    s.Preset = ranBefore && IsPreset(preset) ? preset : "balanced";
                }

                // It followed the liquid then, on that curve
                if(RoleOf(fan) == "vrm" && s.Source == null && s.Mode != "curve") s.Source = "liquid";
            }

            if(clock >= KeepsForSeconds)
            {
                keeping = false;
                dirty   = true;
            }
        }

        //--------------------------------------------------------------------//
        // The name of a pump that spun before and now stands still, or ""    //
        //--------------------------------------------------------------------//
        string StoppedPump(double dt)
        {
            string stopped = "";

            foreach(Fan fan in fans)
            {
                bool still = RoleOf(fan) != "vrm" && IsPart(fan) && Runs(fan) && fan.EverSpun && CurrentRpm(fan) == 0;
                fan.StoppedSeconds = still ? fan.StoppedSeconds + dt : 0;

                if(fan.StoppedSeconds >= PumpStoppedFor)
                {
                    stopped = SettingsFor(fan).Name ?? fan.AutoName;
                }
            }

            return stopped;
        }

        //--------------------------------------------------------------------//
        // One step of finding a quiet speed                                  //
        //--------------------------------------------------------------------//
        void Tune(bool critical, double dt)
        {
            if(tuning == null || !tuning.Active)
            {
                return;
            }

            Fan fan = fans.FirstOrDefault(f => f.Id == tuning.Id);

            if(fan == null || !Runs(fan))                                         tuning.End("stopped");
            else if((DateTime.UtcNow - lastWatched).TotalSeconds > 5)             tuning.End("left");     // the app is gone
            else if(CurrentRpm(fan) == 0)                                         tuning.End("pump");
            else if(double.IsNaN(cpuTemp))                                        tuning.End("blind");
            else if(critical || cpuTemp >= Tuning.CpuLimit || liquidTemp >= Tuning.LiquidLimit || vrmTemp >= Tuning.VrmLimit) tuning.End("warm");
            else
            {
                // A step counts once the fan has got there
                tuning.Seconds = fan.Applied >= 0 && Math.Abs(fan.Applied - tuning.Percent) < 0.5 ? tuning.Seconds + dt : 0;
                double floor   = Floor(fan, SettingsFor(fan));

                if(tuning.State == "lowest")
                {
                    if(tuning.Seconds >= Tuning.LowestStays) tuning.End("left");
                }
                else if(tuning.Seconds >= Tuning.StepSeconds)
                {
                    tuning.Percent = Math.Max(floor, tuning.Percent - Tuning.Step);
                    tuning.Seconds = 0;
                    if(tuning.Percent <= floor) tuning.State = "lowest";
                }
            }
        }

        // start | keep | stop, from the app
        public void FindQuiet(string id, string what)
        {
            lock(sync)
            {
                Fan fan = fans.FirstOrDefault(f => f.Id == id);
                lastWatched = DateTime.UtcNow;

                if(what == "start" && fan != null && IsPart(fan) && Runs(fan) && Floor(fan, SettingsFor(fan)) < Tuning.Start)
                {
                    tuning = new Tuning { Id = id };
                    if(double.IsNaN(cpuTemp))                                                           tuning.End("blind");
                    else if(cpuTemp >= Tuning.CpuToStart || liquidTemp >= Tuning.LiquidLimit || vrmTemp >= Tuning.VrmLimit) tuning.End("warm");
                }
                else if(tuning != null && tuning.Active && tuning.Id == id && fan != null)
                {
                    if(what == "keep")
                    {
                        FanSettings s = SettingsFor(fan);
                        s.Level = Math.Round(Math.Max(Floor(fan, s), Math.Min(100.0, fan.Applied)));
                        s.Mode  = "preset";
                        s.Own   = null;
                        tuning.End("kept");
                        SaveConfig();
                    }
                    else if(what == "stop")
                    {
                        tuning.End("stopped");
                    }
                }
            }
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

            if(!Runs(fan))
            {
                // A cooler whose screen we run has its own program paused, so its
                // pump may be stuck at a slow speed: once it gets hot, step in
                return critical && fan.OwnSwitch && s.Mode != "auto" ? 100.0 : double.NaN;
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
            else if(tuning != null && tuning.Active && tuning.Id == fan.Id)
            {
                target = tuning.Percent;
            }
            else if(s.Mode == "fixed")
            {
                target = s.Fixed;
            }
            else
            {
                string role = RoleOf(fan);
                target = s.Mode == "curve" ? CurvePercent(fan, s)
                       : role == "pump"    ? PumpPercent(fan)
                       // One cable for all of it: enough for the pump, and for its radiator
                       : role == "aio"     ? Both(PumpPercent(fan), CurvePercent(fan, s))
                       : CurvePercent(fan, s);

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
        // The preset a fan runs on: its own, or the one for all fans. A pump //
        // or VRM fan only has its own, Balanced at first; Full takes all     //
        //--------------------------------------------------------------------//
        string PresetOf(Fan fan)
        {
            if(enabled && preset == "full") return preset;
            return SettingsFor(fan).Preset ?? (enabled && !IsPart(fan) ? preset : "balanced");
        }

        // Fans without a curve of their own run on Balanced under Custom
        string CurveKey(Fan fan)
        {
            string key = PresetOf(fan);
            return IsPreset(key) ? key : "balanced";
        }

        double PumpPercent(Fan fan)
        {
            double level = PumpLevel(fan);

            // The liquid says when more flow helps. A CPU that jumps about says
            // little while the liquid is cool, so then only near its limit.
            // With neither there is nothing to go by: back to its own control
            double wanted = double.IsNaN(liquidControl)
                          ? double.IsNaN(cpuControl) ? double.NaN : Evaluate(PumpShape(fan, false), cpuControl)
                          : Math.Max(Evaluate(PumpShape(fan, true), liquidControl),
                                     double.IsNaN(cpuControl) ? 0 : Evaluate(new[] { new[] { 88.0, level }, new[] { 95.0, 100.0 } }, cpuControl));

            return wanted <= level ? level : Math.Ceiling(wanted / PumpLevelStep - 0.01) * PumpLevelStep;
        }

        double PumpLevel(Fan fan)
        {
            FanSettings s = SettingsFor(fan);
            return Math.Max(Floor(fan, s), s.Level > 0 ? s.Level : PumpLevels[CurveKey(fan)]);
        }

        double[][] PumpShape(Fan fan, bool liquid)
        {
            double level = PumpLevel(fan);
            return liquid ? new[] { new[] { 40.0, level }, new[] { 45.0, 100.0 } } : new[] { new[] { 80.0, level }, new[] { 90.0, 100.0 } };
        }

        double VrmPercent(Fan fan, bool byVrm)
        {
            double heat = byVrm ? vrmControl : cpuHeat;

            // A CPU near its limit pulls all its power through the VRMs
            double guard = double.IsNaN(cpuControl) ? 0 : Evaluate(new[] { new[] { 88.0, 0.0 }, new[] { 95.0, 100.0 } }, cpuControl);
            return double.IsNaN(heat) ? double.NaN : Math.Max(guard, Evaluate(VrmShape(fan, byVrm), heat));
        }

        double[][] VrmShape(Fan fan, bool byVrm)
        {
            FanSettings s     = SettingsFor(fan);
            double[][]  shape = (byVrm ? VrmPresets : VrmByCpuPresets)[CurveKey(fan)];
            return s.Level > 0 ? new[] { new[] { shape[1][0], s.Level }, new[] { shape[3][0], 100.0 } } : shape;
        }

        // The curve a pump or VRM fan runs on, for the app to draw
        double[][] ShapeOf(Fan fan)
        {
            string role = RoleOf(fan), source = SourceFor(fan, SettingsFor(fan));

            return role == "vrm" ? source == "vrm" || source == "cpu" ? VrmShape(fan, source == "vrm") : CurveFor(fan, source)
                 : role == "aio" ? CurveFor(fan, source).Select(p => new[] { p[0], Math.Max(p[1], PumpLevel(fan)) }).ToArray()
                 : PumpShape(fan, source == "liquid");
        }

        // Its preset's curve. A quiet speed the user picked by ear for a VRM fan
        // or a cooler on one cable holds for as long as one can be picked, and
        // rises to full from there
        double[][] CurveFor(Fan fan, string source)
        {
            double[][] shape = (source == "liquid" ? LiquidPresets : source == "gpu" ? GpuPresets : CpuPresets)[CurveKey(fan)];
            double     level = IsPart(fan) ? SettingsFor(fan).Level : 0;

            return level <= 0         ? shape
                 : source == "liquid" ? new[] { new[] { Tuning.LiquidLimit, level }, new[] { 45.0, 100.0 } }
                 : new[] { new[] { Tuning.CpuToStart, level }, new[] { shape[shape.Length - 1][0], 100.0 } };
        }

        // Unlike MaxOf: without either reading there is no safe answer
        static double Both(double a, double b)
        {
            return double.IsNaN(a) || double.IsNaN(b) ? double.NaN : Math.Max(a, b);
        }

        string SourceFor(Fan fan, FanSettings s)
        {
            string role = RoleOf(fan);
            if(role == "pump" && s.Mode != "curve") return double.IsNaN(liquidControl) ? "cpu" : "liquid";
            if(s.Source != null) return s.Source;
            if(fan.IsGpu)        return "gpu";
            if(role == "vrm") return double.IsNaN(vrmControl) ? "cpu" : "vrm";

            // Case fans clear heat from everything. A CPU cooler follows the CPU,
            // or the liquid once an AIO reports it: that is what its radiator
            // cools, and it never jumps. An own curve stays on the scale it was drawn for
            string name   = ((s.Name ?? "") + " " + (fan.AutoName ?? "")).ToLowerInvariant();
            bool   cooler = fan.OfCooler || role != "fans" || (s.Role == null && (name.Contains("cpu") || name.Contains("radiator")));
            return !cooler ? "max" : (s.Mode != "curve" && !double.IsNaN(liquidTemp)) ? "liquid" : "cpu";
        }

        double CurvePercent(Fan fan, FanSettings s)
        {
            string source = SourceFor(fan, s);

            // A VRM fan has curves of its own. One the user drew for a reading that
            // is missing gives way to them too
            if(RoleOf(fan) == "vrm" && (source == "vrm" || source == "cpu") && (s.Mode != "curve" || s.Curve == null || (source == "vrm" && double.IsNaN(vrmControl))))
            {
                return VrmPercent(fan, source == "vrm" && !double.IsNaN(vrmControl));
            }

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
                            : source == "vrm" ? vrmControl
                            : source == "gpu" ? gpuControl
                            : source == "cpu" ? cpuControl
                            : double.IsNaN(cpuControl) ? cpuControl : MaxOf(cpuControl, gpuControl);
                return double.IsNaN(temp) ? double.NaN : Evaluate(s.Curve.ToArray(), temp);
            }

            double cpu = double.IsNaN(cpuControl) ? double.NaN : Evaluate(CurveFor(fan, "cpu"), cpuControl);
            double gpu = double.IsNaN(gpuControl) ? double.NaN : Evaluate(CurveFor(fan, "gpu"), gpuControl);

            switch(source)
            {
                // Cool liquid and a CPU near its limit: cool hard all the same
                case "liquid": return MaxOf(Evaluate(CurveFor(fan, "liquid"), liquidControl),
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
                bool eligible = !double.IsNaN(fan.Planned) && !fan.Instant && !fan.IsGpu && !IsPart(fan)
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
            else if(fan.Applied - target < HoldBand && SettingsFor(fan).Mode != "fixed" && RoleOf(fan) != "pump" && !Finding(fan))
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

            // A pump or VRM fan found below its safe minimum doesn't ease up to it
            if(IsPart(fan))
            {
                next = Math.Max(next, Math.Min(target, Floor(fan, SettingsFor(fan))));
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

        static bool IsPumpName(string text)
        {
            string name = text.ToLowerInvariant();
            return name.Contains("pump") || (name.Contains("aio") && !name.Contains("fan"));
        }

        // What it is: the device says so, or the user, or else its name
        static string RoleOf(Fan fan, FanSettings s)
        {
            return fan.ExternalPump ? "pump" : fan.ExternalVrm ? "vrm"
                 : s.Role ?? (!fan.IsGpu && IsPumpName((s.Name ?? "") + " " + (fan.AutoName ?? "")) ? "pump" : "fans");
        }

        static bool IsRole(string role) { return IsPart(role) || role == "fans" || role == "radiator"; }
        static bool IsPart(string role) { return role == "pump" || role == "vrm" || role == "aio"; }

        string RoleOf(Fan fan)  { return RoleOf(fan, SettingsFor(fan)); }
        bool   IsPart(Fan fan)  { return IsPart(RoleOf(fan)); }
        bool   Finding(Fan fan) { return tuning != null && tuning.Active && tuning.Id == fan.Id; }

        // Whether we run it at all. A pump or VRM fan has a switch of its own; a
        // plug nobody has named stays with the motherboard, as it may be a pump
        bool Runs(Fan fan)
        {
            FanSettings s = SettingsFor(fan);
            return s.Mode != "auto" && (IsPart(fan) ? s.On == true
                                      : enabled && (!fan.Plug || s.Role != null || s.On == true));
        }

        static double Floor(Fan fan, FanSettings s)
        {
            string role  = RoleOf(fan, s);
            double floor = role == "vrm" ? 30.0 : !IsPart(role) ? 20.0 : s.Slowest > 0 ? s.Slowest : 50.0;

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
                fan.ExternalVrm     = o["vrm"] is JsonValue v && v.TryGetValue(out bool vrm) && vrm;
                // Kept with its settings, so they say what it is while the cooler is away
                SettingsFor(fan).Role = fan.ExternalPump ? "pump" : fan.ExternalVrm ? "vrm" : null;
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
        // Read every sensor: CPU, graphics card, and the VRMs where the      //
        // motherboard reports them                                           //
        //--------------------------------------------------------------------//
        Temperatures ReadTemperatures()
        {
            computer.Accept(visitor);

            if(controllersOpened)
            {
                controllers.Accept(visitor);
            }

            double cpu = double.NaN, gpu = double.NaN, vrm = double.NaN, cpuBusy = double.NaN, gpuBusy = double.NaN;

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
                else if(hardware.HardwareType == HardwareType.Motherboard || hardware.HardwareType == HardwareType.SuperIO || hardware.HardwareType == HardwareType.EmbeddedController)
                {
                    // An input with no sensor on it reads far off: only what a VRM can be
                    foreach(ISensor sensor in hardware.Sensors.Where(s => s.SensorType == SensorType.Temperature && s.Value > 15 && s.Value < 125))
                    {
                        string name = sensor.Name.ToUpperInvariant();
                        if(name.Contains("VRM") || name.Contains("MOS")) vrm = MaxOf(vrm, sensor.Value.Value);
                    }
                }
            }

            List<Part> parts = AllHardware().Select(h => Sensors.Of(h.HardwareType, h.Name, h.Sensors)).Where(p => p != null).ToList();

            lock(sync)
            {
                measured = parts;
                cpuLoad  = cpuBusy;
                gpuLoad  = gpuBusy;
            }

            return new Temperatures(cpu, gpu, vrm);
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

                    list.Add(new JsonObject
                    {
                        ["id"]       = fan.Id,
                        ["name"]     = s.Name ?? fan.AutoName,
                        ["auto_name"]= fan.AutoName,
                        ["hardware"] = fan.HardwareName,
                        ["gpu"]      = fan.IsGpu,
                        ["rpm"]      = fan.External ? Math.Round(fan.ExternalRpm) : (fan.Rpm != null && fan.Rpm.Value.HasValue ? Math.Round(fan.Rpm.Value.Value) : -1),
                        ["has_rpm"]  = fan.External || fan.Rpm != null,
                        ["percent"]  = fan.External ? Math.Round(fan.ExternalPercent) : Math.Round(fan.ControlSensor?.Value ?? -1f),
                        ["target"]   = Math.Round(fan.Target),
                        ["software"] = fan.Software,
                        ["ever_spun"]= fan.External || fan.EverSpun,
                        ["mode"]     = s.Mode,
                        ["preset"]   = PresetOf(fan) == "full" && !IsPart(fan) ? "full" : IsPart(fan) ? s.Preset ?? "balanced" : CurveKey(fan),
                        ["source"]   = SourceFor(fan, s),
                        ["pump"]     = RoleOf(fan) == "pump" || RoleOf(fan) == "aio",
                        ["role"]     = RoleOf(fan),
                        ["part"]     = IsPart(fan),
                        ["on"]       = Runs(fan),
                        ["unnamed"]  = fan.Plug && s.Role == null,      // the user has not said what it is
                        ["plug"]     = fan.Plug,
                        ["level"]    = s.Level,
                        ["shape"]    = IsPart(fan) ? Points(ShapeOf(fan)) : new JsonArray(),
                        ["own_switch"] = fan.OwnSwitch,
                        ["card_auto"]= fan.IsGpu && s.Mode == "preset",
                        ["synced"]   = !double.IsNaN(fan.SyncTargetRpm),
                        ["target_rpm"] = double.IsNaN(fan.SyncTargetRpm) ? -1 : Math.Round(fan.SyncTargetRpm),
                        ["max_rpm"]  = s.MaxRpm > 0 ? Math.Round(s.MaxRpm) : -1,
                        ["fixed"]    = s.Fixed,
                        ["curve"]    = Points(s.Curve),
                        ["floor"]    = Floor(fan, s),
                    });
                }

                bool blind    = opened && fans.Any(Runs) && double.IsNaN(cpuTemp);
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
                    ["cpu_power"] = PowerOf("cpu"),
                    ["gpu_power"] = PowerOf("gpu"),
                    ["liquid"]    = double.IsNaN(liquidTemp) ? (JsonNode)null : Math.Round(liquidTemp, 1),
                    ["vrm"]       = double.IsNaN(vrmTemp) ? (JsonNode)null : Math.Round(vrmTemp, 1),
                    ["pump_stopped"] = stoppedPump,
                    ["liquid_hot"]   = liquidHot,
                    ["tuning"]    = tuning == null ? null : new JsonObject { ["id"] = tuning.Id, ["state"] = tuning.State, ["reason"] = tuning.Reason, ["percent"] = Math.Round(tuning.Percent) },
                    ["cpu_name"]  = cpuName,
                    ["gpu_name"]  = gpuName,
                    ["critical"]  = (!double.IsNaN(cpuTemp) && cpuTemp >= CpuCritical) || (!double.IsNaN(gpuTemp) && gpuTemp >= GpuCritical),
                    ["error"]     = error.Length > 0 ? error : blind ? NoCpuTemperature(HasDriver) : gpuBlind ? NoGpuTemperature : "",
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
                    // a fan's own setting; Custom gives that
                    // back. A pump or VRM fan has its own, and keeps it
                    foreach(FanSettings s in settings.Where(x => !IsPart(x.Key, x.Value)).Select(x => x.Value))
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

                    if(f["role"] is JsonValue ro && ro.TryGetValue(out string role))
                    {
                        SetRole(fans.FirstOrDefault(x => x.Id == id), s, role, f["cooler"] is JsonValue co && co.TryGetValue(out string cooler) ? cooler : "unknown");
                    }

                    // What a plug's name only hints at has to be said first: how
                    // slow it may go depends on the cooler
                    if(f["on"] is JsonValue sw && sw.TryGetValue(out bool switched) && (!switched || s.Role != null || !fans.Any(x => x.Id == id && x.Plug)))
                    {
                        s.On = switched;
                        if(switched && s.Mode == "auto") s.Mode = "preset";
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

                        if((mode == "fixed" || mode == "curve") && !IsPart(id, s))
                        {
                            preset = "custom";
                        }
                    }

                    if(f["preset"] is JsonValue pr && pr.TryGetValue(out string alone) && IsPreset(alone))
                    {
                        s.Preset = alone;
                        s.Level  = 0;
                        s.Mode   = "preset";
                        s.Own    = null;
                    }

                    if(f["level"] is JsonValue le && le.TryGetValue(out double level)) s.Level = Math.Max(0, Math.Min(100, level));

                    if(f["source"] is JsonValue src && src.TryGetValue(out string source) && (source == "cpu" || source == "gpu" || source == "max" || source == "liquid" || source == "vrm"))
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

        bool IsPart(string id, FanSettings s)
        {
            Fan fan = fans.FirstOrDefault(x => x.Id == id);
            return IsPart(fan != null ? RoleOf(fan, s) : s.Role);
        }

        //--------------------------------------------------------------------//
        // The user says what is on a plug. What was found out about the      //
        // plug before was about something else, so it starts afresh; a pump  //
        // or VRM fan stays off until it is switched on                       //
        //--------------------------------------------------------------------//
        void SetRole(Fan fan, FanSettings s, string role, string cooler)
        {
            double slowest = role == "pump" || role == "aio" ? CoolerFloors[CoolerFloors.ContainsKey(cooler) ? cooler : "unknown"] : 0;

            if(fan == null || !fan.Plug || !IsRole(role) || (s.Role == role && s.Slowest == slowest))
            {
                return;
            }

            bool part = IsPart(role), ran = Runs(fan);
            s.Role    = role;
            s.On      = part ? ran : (bool?)null;
            s.Slowest = slowest;
            s.Level   = s.StallFloor = s.MinRpm = s.MaxRpm = 0;
            s.Mode    = "preset";
            s.Preset  = s.Own = s.Source = null;
            s.Curve   = null;
            log.Write($"{fan.AutoName} is now: {role}" + (s.Slowest > 0 ? $", never below {s.Slowest:0}%" : ""));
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

        static JsonArray Points(IEnumerable<double[]> curve)
        {
            var points = new JsonArray();
            if(curve != null) foreach(double[] point in curve) points.Add(new JsonArray(point[0], point[1]));
            return points;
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
                keeping   = !(root["parts_switched"] is JsonValue ps && ps.TryGetValue(out bool done) && done);
                ranBefore = keeping && enabled;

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
                        if(f["role"]   is JsonValue ro && ro.TryGetValue(out string role) && IsRole(role)) s.Role = role;
                        if(f["on"]     is JsonValue sw && sw.TryGetValue(out bool switched)) s.On     = switched;
                        if(f["slowest"] is JsonValue sl && sl.TryGetValue(out double slowest)) s.Slowest = Math.Max(50, Math.Min(100, slowest));
                        if(f["level"]  is JsonValue le && le.TryGetValue(out double level))  s.Level  = Math.Max(0, Math.Min(100, level));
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

                    list[entry.Key] = new JsonObject
                    {
                        ["name"]   = s.Name,
                        ["mode"]   = s.Mode,
                        ["own"]    = s.Own,
                        ["preset"] = s.Preset,
                        ["source"] = s.Source,
                        ["role"]   = s.Role,
                        ["on"]     = s.On,
                        ["slowest"] = s.Slowest > 0 ? s.Slowest : (double?)null,
                        ["level"]  = s.Level,
                        ["fixed"]  = s.Fixed,
                        ["curve"]  = Points(s.Curve),
                        ["max_rpm"]     = Math.Round(s.MaxRpm),
                        ["min_rpm"]     = Math.Round(s.MinRpm),
                        ["stall_floor"] = Math.Round(s.StallFloor),
                    };
                }

                var root = new JsonObject { ["enabled"] = enabled, ["preset"] = preset, ["sync_rpm"] = syncRpm, ["parts_switched"] = !keeping, ["fans"] = list };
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
    // The last 24 hours, a minute at a time, with the lowest and highest of   //
    // each. Written as qt/TrapShackQml/Readings.js has them                   //
    //------------------------------------------------------------------------//
    sealed class DayOfReadings
    {
        const long Minute = 60000, Day = 1440 * Minute;

        static readonly string[] Names = { "cpu", "gpu", "liquid", "vrm", "cpuLoad", "gpuLoad", "memory", "fans", "pump" };

        sealed class Span
        {
            public long     Last;
            public int      Count;
            public int[]    Of   = new int[Names.Length];
            public float[]  Sum  = new float[Names.Length], Low = new float[Names.Length], High = new float[Names.Length];
        }

        readonly LinkedList<Span> spans = new LinkedList<Span>();

        public void Add(long now, double[] values)
        {
            // The PC's clock was set back: what comes after now never was
            while(spans.Last != null && spans.Last.Value.Last > now) spans.RemoveLast();
            while(spans.First != null && spans.First.Value.Last < now - Day) spans.RemoveFirst();

            if(spans.Last == null || spans.Last.Value.Last / Minute != now / Minute) spans.AddLast(new Span());

            Span span = spans.Last.Value;
            span.Last = now;
            span.Count++;

            for(int i = 0; i < Names.Length; i++)
            {
                if(double.IsNaN(values[i]) || values[i] < 0) continue;

                float value  = (float)values[i];
                span.Low[i]  = span.Of[i] == 0 ? value : Math.Min(span.Low[i], value);
                span.High[i] = span.Of[i] == 0 ? value : Math.Max(span.High[i], value);
                span.Sum[i] += value;
                span.Of[i]++;
            }
        }

        public JsonArray List()
        {
            var list = new JsonArray();

            foreach(Span span in spans)
            {
                var low  = new JsonObject();
                var high = new JsonObject();
                var one  = new JsonObject { ["t"] = span.Last, ["n"] = span.Count, ["wide"] = Minute, ["lo"] = low, ["hi"] = high };

                for(int i = 0; i < Names.Length; i++)
                {
                    if(span.Of[i] == 0) continue;
                    one[Names[i]]  = Math.Round((double)span.Sum[i] / span.Of[i], 1);
                    low[Names[i]]  = Math.Round((double)span.Low[i], 1);
                    high[Names[i]] = Math.Round((double)span.High[i], 1);
                }
                list.Add(one);
            }
            return list;
        }

        public static void SelfTest(Action<bool, string> check)
        {
            var        day   = new DayOfReadings();
            const long start = 1766600000000 / Minute * Minute;
            double[]   Values(double cpu) { return new[] { cpu, 60, double.NaN, double.NaN, 20, 30, 40, 1200, -1 }; }

            // Two days, a reading every ten seconds, one of them hot
            for(long s = 0; s < 2 * 86400; s += 10) day.Add(start + s * 1000, Values(s == 100000 ? 97 : 50));

            JsonArray  list = day.List();
            JsonObject hot  = list.Select(x => (JsonObject)x).FirstOrDefault(x => (double)x["hi"]["cpu"] == 97);
            check(list.Count >= 1440 && list.Count <= 1441, "a day of readings and no more is kept");
            check(hot != null && (double)hot["lo"]["cpu"] == 50 && Math.Abs((double)hot["cpu"] - 57.8) < 0.1 && (int)hot["n"] == 6, "each minute has its average, lowest and highest");
            check(list.All(x => ((JsonObject)x)["liquid"] == null && ((JsonObject)x)["pump"] == null), "what the PC doesn't report is left out");
            check(list.ToJsonString().Length < 700000, "a day of readings fits one answer");

            day.Add(start + 86400 * 1000L, Values(50));
            check((long)day.List().Last()["t"] == start + 86400 * 1000L, "a clock set back leaves nothing from later");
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
        [System.Runtime.InteropServices.StructLayout(System.Runtime.InteropServices.LayoutKind.Sequential)]
        struct Status
        {
            public uint  Length, Load;
            public ulong TotalPhysical, FreePhysical, TotalPage, FreePage, TotalVirtual, FreeVirtual, FreeExtended;
        }

        [System.Runtime.InteropServices.DllImport("kernel32.dll")]
        static extern bool GlobalMemoryStatusEx(ref Status status);

        public static double UsedGb()
        {
            var status = new Status { Length = (uint)System.Runtime.InteropServices.Marshal.SizeOf<Status>() };
            return GlobalMemoryStatusEx(ref status) ? (status.TotalPhysical - status.FreePhysical) / (1024.0 * 1024.0 * 1024.0) : double.NaN;
        }

        // How much of the PC's memory is in use, in percent
        public static double Load()
        {
            var status = new Status { Length = (uint)System.Runtime.InteropServices.Marshal.SizeOf<Status>() };
            return GlobalMemoryStatusEx(ref status) && status.TotalPhysical > 0 ? 100.0 * (status.TotalPhysical - status.FreePhysical) / status.TotalPhysical : double.NaN;
        }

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
