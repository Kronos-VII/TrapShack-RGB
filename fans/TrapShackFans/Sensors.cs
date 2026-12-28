//----------------------------------------------------------------------------//
// Sensors.cs                                                                 //
//                                                                            //
//   Every reading worth looking at, by the part it belongs to: a few plainly //
//   named ones each instead of the hundreds the hardware reports, with how   //
//   low and high each has been. Only shown: the fans never go by these.      //
//                                                                            //
//   This file is part of the TrapShack RGB project                           //
//   SPDX-License-Identifier: GPL-2.0-or-later                                //
//----------------------------------------------------------------------------//

using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json.Nodes;
using LibreHardwareMonitor.Hardware;
using Microsoft.Win32.SafeHandles;

namespace TrapShackFans
{
    sealed class Reading
    {
        public string Name;
        public string Unit;         // C, %, MHz, W, RPM or GB
        public string Heat = "";    // for a temperature: which scale says how warm it is
        public double Value;
    }

    sealed class Part
    {
        public string        Kind;  // cpu, gpu, memory, cooling, board or drive
        public string        Name;
        public List<Reading> Readings = new List<Reading>();
    }

    sealed class Sensors
    {
        sealed class Range
        {
            public double Low, High;
        }

        List<Part>                         parts  = new List<Part>();
        readonly Dictionary<string, Range> ranges = new Dictionary<string, Range>();
        DateTime                           since   = DateTime.UtcNow;

        public void Keep(List<Part> now)
        {
            parts = now;

            foreach(Part part in now)
            foreach(Reading reading in part.Readings)
            {
                string key = Key(now, part, reading);

                if(!ranges.TryGetValue(key, out Range range))
                {
                    ranges[key] = range = new Range { Low = reading.Value, High = reading.Value };
                }

                range.Low  = Math.Min(range.Low,  reading.Value);
                range.High = Math.Max(range.High, reading.Value);
            }
        }

        // Lowest and highest count from now on
        public void Restart()
        {
            ranges.Clear();
            since = DateTime.UtcNow;
            Keep(parts);
        }

        public JsonObject Answer()
        {
            var list = new JsonArray();

            foreach(Part part in parts)
            {
                var readings = new JsonArray();

                foreach(Reading reading in part.Readings)
                {
                    Range range = ranges[Key(parts, part, reading)];

                    readings.Add(new JsonObject
                    {
                        ["name"]  = reading.Name,
                        ["unit"]  = reading.Unit,
                        ["heat"]  = reading.Heat,
                        ["value"] = Math.Round(reading.Value, 1),
                        ["low"]   = Math.Round(range.Low,  1),
                        ["high"]  = Math.Round(range.High, 1),
                    });
                }

                list.Add(new JsonObject { ["kind"] = part.Kind, ["name"] = part.Name, ["readings"] = readings });
            }

            return new JsonObject { ["ok"] = true, ["since"] = new DateTimeOffset(since).ToUnixTimeMilliseconds(), ["parts"] = list };
        }

        // Two drives of the same make are told apart by which comes first
        static string Key(List<Part> parts, Part part, Reading reading)
        {
            int place = parts.TakeWhile(p => p != part).Count(p => p.Kind == part.Kind && p.Name == part.Name);
            return part.Kind + "/" + part.Name + "/" + place + "/" + reading.Name;
        }

        //--------------------------------------------------------------------//
        // What a processor, graphics card or motherboard reports, as people  //
        // call it. Null: nothing worth showing                               //
        //--------------------------------------------------------------------//
        public static Part Of(HardwareType type, string name, IEnumerable<ISensor> from)
        {
            List<ISensor> sensors = from.Where(s => s.Value.HasValue && !float.IsNaN(s.Value.Value) && !float.IsInfinity(s.Value.Value)).ToList();
            var           part    = new Part { Name = name };

            void Add(string called, string unit, string heat, double? value)
            {
                if(value.HasValue) part.Readings.Add(new Reading { Name = called, Unit = unit, Heat = heat, Value = value.Value });
            }

            double? First(SensorType kind, double least, double most, params string[] names)
            {
                foreach(string wanted in names)
                {
                    ISensor match = sensors.FirstOrDefault(s => s.SensorType == kind && string.Equals(s.Name, wanted, StringComparison.OrdinalIgnoreCase)
                                                             && s.Value.Value > least && s.Value.Value < most);
                    if(match != null) return match.Value.Value;
                }
                return null;
            }

            double? Heat(params string[] names) => First(SensorType.Temperature, 0, 150, names);

            // Idle is 0 %, which counts
            double? Load(params string[] names) => First(SensorType.Load, -0.1, 100.1, names);

            switch(type)
            {
                case HardwareType.Cpu:
                    part.Kind = "cpu";
                    Add("Temperature",  "C",   "cpu", Heat("Core (Tctl/Tdie)", "CPU Package", "Package", "Core (Tdie)", "Core (Tctl)", "Core Max"));
                    Add("Hottest Core", "C",   "cpu", Heat("CCDs Max (Tdie)", "CCD1 (Tdie)", "Core Max"));
                    Add("Load",         "%",   "",    Load("CPU Total"));
                    Add("Busiest Core", "%",   "",    Load("CPU Core Max"));
                    Add("Fastest Core", "MHz", "",    sensors.Where(s => s.SensorType == SensorType.Clock && s.Value.Value > 0 && s.Name.Contains("Core #") && !s.Name.Contains("Effective"))
                                                             .Select(s => (double?)s.Value.Value).Max());
                    Add("Power",        "W",   "",    First(SensorType.Power, 0, 1500, "Package", "CPU Package"));
                    break;

                case HardwareType.GpuNvidia:
                case HardwareType.GpuAmd:
                case HardwareType.GpuIntel:
                    part.Kind = "gpu";
                    Add("Temperature",  "C",   "gpu",     Heat("GPU Core"));
                    Add("Hot Spot",     "C",   "hotspot", Heat("GPU Hot Spot"));
                    Add("Memory Heat",  "C",   "vram",    Heat("GPU Memory Junction", "GPU Memory"));
                    Add("Load",         "%",   "",        Load("GPU Core"));
                    Add("Clock",        "MHz", "",        First(SensorType.Clock, 0, 10000, "GPU Core"));
                    Add("Power",        "W",   "",        First(SensorType.Power, 0, 2000, "GPU Package", "GPU Board Power", "GPU Power", "GPU Core"));
                    Add("Memory Used",  "GB",  "",        First(SensorType.SmallData, 0, 1e6, "GPU Memory Used") / 1024.0);
                    break;

                case HardwareType.Motherboard:
                case HardwareType.SuperIO:
                case HardwareType.EmbeddedController:
                    part.Kind = "board";
                    foreach(ISensor sensor in sensors.Where(s => s.SensorType == SensorType.Temperature && s.Value.Value > 5 && s.Value.Value < 120))
                    {
                        string called = OnBoard(sensor.Name);
                        if(called != null && !part.Readings.Any(r => r.Name == called))
                        {
                            Add(called, "C", called == "VRM" ? "vrm" : "board", sensor.Value.Value);
                        }
                    }
                    break;
            }

            return part.Readings.Count > 0 ? part : null;
        }

        // The processor's own reading is the better one, and an input nobody
        // has named says nothing
        static string OnBoard(string name)
        {
            string big = name.ToUpperInvariant();

            if(big.StartsWith("CPU") || big.StartsWith("CORE") || big.StartsWith("TEMPERATURE")) return null;
            if(big.Contains("VRM") || big.Contains("MOS"))     return "VRM";
            if(big.Contains("CHIPSET") || big.Contains("PCH")) return "Chipset";
            if(big == "SYSTEM" || big == "MOTHERBOARD")        return "Motherboard";
            return name;
        }

        //--------------------------------------------------------------------//
        // A board's chips are one board, and the card that does the work     //
        // comes before the one inside the processor                          //
        //--------------------------------------------------------------------//
        public static List<Part> InOrder(IEnumerable<Part> found)
        {
            var all   = found.Where(p => p != null).ToList();
            var board = new Part { Kind = "board", Name = "Motherboard" };

            foreach(Reading reading in all.Where(p => p.Kind == "board").SelectMany(p => p.Readings))
            {
                if(!board.Readings.Any(r => r.Name == reading.Name)) board.Readings.Add(reading);
            }

            double Of(Part part, string name) => part.Readings.FirstOrDefault(r => r.Name == name)?.Value ?? 0;

            var list = all.Where(p => p.Kind == "cpu").ToList();
            list.AddRange(all.Where(p => p.Kind == "gpu").OrderByDescending(p => Of(p, "Memory Used")));
            list.AddRange(all.Where(p => p.Kind == "memory" || p.Kind == "cooling"));
            if(board.Readings.Count > 0) list.Add(board);
            list.AddRange(all.Where(p => p.Kind == "drive"));
            return list;
        }
    }

    //------------------------------------------------------------------------//
    // How warm the drives are, asked of Windows itself: no driver, and no     //
    // wear. Hard disks are left alone, so asking never wakes one up           //
    //------------------------------------------------------------------------//
    static class Drives
    {
        const uint Query           = 0x002D1400;    // IOCTL_STORAGE_QUERY_PROPERTY
        const int  Device          = 0;             // StorageDeviceProperty
        const int  SeekPenalty     = 7;             // StorageDeviceSeekPenaltyProperty
        const int  DeviceHeat      = 52;            // StorageDeviceTemperatureProperty
        const int  Most            = 16;

        [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
        static extern SafeFileHandle CreateFile(string name, uint access, uint share, IntPtr security, uint how, uint flags, IntPtr template);

        [DllImport("kernel32.dll", SetLastError = true)]
        static extern bool DeviceIoControl(SafeFileHandle device, uint code, byte[] input, int inputSize, byte[] output, int outputSize, out int returned, IntPtr overlapped);

        public static List<Part> Read()
        {
            var list = new List<Part>();

            for(int number = 0; number < Most; number++)
            {
                // No access is asked for: only what the drive says about itself
                using(SafeFileHandle drive = CreateFile(@"\\.\PhysicalDrive" + number, 0, 3, IntPtr.Zero, 3, 0, IntPtr.Zero))
                {
                    if(drive.IsInvalid) continue;

                    byte[] spins = Ask(drive, SeekPenalty);
                    byte[] heat  = spins != null && spins.Length > 8 && spins[8] == 0 ? Ask(drive, DeviceHeat) : null;
                    double? celsius = heat == null ? null : Warmest(heat);

                    if(celsius.HasValue)
                    {
                        list.Add(new Part { Kind = "drive", Name = Called(Ask(drive, Device)), Readings = { new Reading { Name = "Temperature", Unit = "C", Heat = "drive", Value = celsius.Value } } });
                    }
                }
            }

            return list;
        }

        static byte[] Ask(SafeFileHandle drive, int property)
        {
            var question = new byte[12];
            var answer   = new byte[1024];
            BitConverter.GetBytes(property).CopyTo(question, 0);

            return DeviceIoControl(drive, Query, question, question.Length, answer, answer.Length, out int size, IntPtr.Zero) ? answer.Take(size).ToArray() : null;
        }

        // STORAGE_TEMPERATURE_DATA_DESCRIPTOR: how many sensors at 12, then
        // 16 bytes each from 24 on, the temperature 2 bytes in. The first is
        // the drive's own summary
        public static double? Warmest(byte[] answer)
        {
            if(answer.Length < 40 || BitConverter.ToUInt16(answer, 12) < 1) return null;

            double celsius = BitConverter.ToInt16(answer, 26);
            return celsius > 0 && celsius < 120 ? celsius : (double?)null;
        }

        // STORAGE_DEVICE_DESCRIPTOR: where the model's name starts is at 16
        public static string Called(byte[] answer)
        {
            int start = answer == null || answer.Length < 20 ? 0 : BitConverter.ToInt32(answer, 16);
            if(start <= 0 || start >= answer.Length) return "Drive";

            int    end  = Array.IndexOf(answer, (byte)0, start);
            string name = Encoding.ASCII.GetString(answer, start, (end < 0 ? answer.Length : end) - start).Trim();
            return name.Length > 0 ? name : "Drive";
        }
    }
}
