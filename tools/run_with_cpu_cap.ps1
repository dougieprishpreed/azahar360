param(
    [Parameter(Mandatory = $true)][string]$FilePath,
    [string[]]$ArgumentList = @(),
    [string]$WorkingDirectory = (Get-Location).Path,
    [ValidateSet("Affinity", "Rate")][string]$Mode = "Affinity",
    [int]$CpuRatePercent = 0,
    [UInt64]$AffinityMask = 0,
    [switch]$BackgroundConsole,
    [string]$StdoutPath,
    [string]$StderrPath
)

$ErrorActionPreference = "Stop"
if ($Mode -eq "Rate" -and ($CpuRatePercent -lt 1 -or $CpuRatePercent -gt 20)) {
    throw "Rate mode requires CpuRatePercent from 1 through 20"
}
if ($Mode -eq "Affinity" -and $CpuRatePercent -ne 0) {
    throw "CpuRatePercent is only valid with Mode=Rate"
}
$file = (Get-Command $FilePath -ErrorAction Stop).Source
$working = (Resolve-Path -LiteralPath $WorkingDirectory).Path
$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$logRoot = Join-Path $root "build/launcher"
New-Item -ItemType Directory -Force -Path $logRoot | Out-Null
$stamp = [DateTime]::UtcNow.ToString("yyyyMMddTHHmmssfffZ")
if (-not $StdoutPath) {
    $StdoutPath = Join-Path $logRoot "stdout-$stamp.log"
}
if (-not $StderrPath) {
    $StderrPath = Join-Path $logRoot "stderr-$stamp.log"
}

Add-Type -Language CSharp -TypeDefinition @'
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

namespace Azahar360Launcher
{
    internal static class NativeMethods
    {
        internal const uint CREATE_SUSPENDED = 0x00000004;
        internal const uint CREATE_UNICODE_ENVIRONMENT = 0x00000400;
        internal const uint CREATE_NO_WINDOW = 0x08000000;
        internal const uint STARTF_USESTDHANDLES = 0x00000100;
        internal const uint GENERIC_READ = 0x80000000;
        internal const uint GENERIC_WRITE = 0x40000000;
        internal const uint FILE_SHARE_READ = 0x00000001;
        internal const uint FILE_SHARE_WRITE = 0x00000002;
        internal const uint CREATE_ALWAYS = 2;
        internal const uint OPEN_EXISTING = 3;
        internal const uint FILE_ATTRIBUTE_NORMAL = 0x80;
        internal const uint BELOW_NORMAL_PRIORITY_CLASS = 0x00004000;
        internal const uint WAIT_FAILED = 0xFFFFFFFF;
        internal const uint JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE = 0x00002000;
        internal const uint JOB_OBJECT_LIMIT_AFFINITY = 0x00000010;
        internal const int JobObjectBasicAccountingInformation = 1;
        internal const int JobObjectExtendedLimitInformation = 9;
        internal const int JobObjectCpuRateControlInformation = 15;
        internal const uint JOB_OBJECT_CPU_RATE_CONTROL_ENABLE = 0x00000001;
        internal const uint JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP = 0x00000004;
        internal const uint ERROR_INSUFFICIENT_BUFFER = 122;
        internal const int RelationProcessorCore = 0;

        [StructLayout(LayoutKind.Sequential)]
        internal struct SECURITY_ATTRIBUTES
        {
            internal int nLength;
            internal IntPtr lpSecurityDescriptor;
            internal bool bInheritHandle;
        }

        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        internal struct STARTUPINFO
        {
            internal int cb;
            internal string lpReserved;
            internal string lpDesktop;
            internal string lpTitle;
            internal int dwX;
            internal int dwY;
            internal int dwXSize;
            internal int dwYSize;
            internal int dwXCountChars;
            internal int dwYCountChars;
            internal int dwFillAttribute;
            internal int dwFlags;
            internal short wShowWindow;
            internal short cbReserved2;
            internal IntPtr lpReserved2;
            internal IntPtr hStdInput;
            internal IntPtr hStdOutput;
            internal IntPtr hStdError;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct PROCESS_INFORMATION
        {
            internal IntPtr hProcess;
            internal IntPtr hThread;
            internal int dwProcessId;
            internal int dwThreadId;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct IO_COUNTERS
        {
            internal ulong ReadOperationCount;
            internal ulong WriteOperationCount;
            internal ulong OtherOperationCount;
            internal ulong ReadTransferCount;
            internal ulong WriteTransferCount;
            internal ulong OtherTransferCount;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct JOBOBJECT_BASIC_LIMIT_INFORMATION
        {
            internal long PerProcessUserTimeLimit;
            internal long PerJobUserTimeLimit;
            internal uint LimitFlags;
            internal UIntPtr MinimumWorkingSetSize;
            internal UIntPtr MaximumWorkingSetSize;
            internal uint ActiveProcessLimit;
            internal UIntPtr Affinity;
            internal uint PriorityClass;
            internal uint SchedulingClass;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct JOBOBJECT_EXTENDED_LIMIT_INFORMATION
        {
            internal JOBOBJECT_BASIC_LIMIT_INFORMATION BasicLimitInformation;
            internal IO_COUNTERS IoInfo;
            internal UIntPtr ProcessMemoryLimit;
            internal UIntPtr JobMemoryLimit;
            internal UIntPtr PeakProcessMemoryUsed;
            internal UIntPtr PeakJobMemoryUsed;
        }

        [StructLayout(LayoutKind.Explicit, Size = 8)]
        internal struct JOBOBJECT_CPU_RATE_CONTROL_INFORMATION
        {
            [FieldOffset(0)] internal uint ControlFlags;
            [FieldOffset(4)] internal uint CpuRate;
            [FieldOffset(4)] internal uint Weight;
            [FieldOffset(4)] internal ushort MinRate;
            [FieldOffset(6)] internal ushort MaxRate;
        }

        [StructLayout(LayoutKind.Sequential)]
        internal struct JOBOBJECT_BASIC_ACCOUNTING_INFORMATION
        {
            internal long TotalUserTime;
            internal long TotalKernelTime;
            internal long ThisPeriodTotalUserTime;
            internal long ThisPeriodTotalKernelTime;
            internal uint TotalPageFaultCount;
            internal uint TotalProcesses;
            internal uint ActiveProcesses;
            internal uint TotalTerminatedProcesses;
        }

        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        internal static extern IntPtr CreateJobObjectW(IntPtr attributes, string name);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern bool SetInformationJobObject(
            IntPtr job, int infoClass, IntPtr info, uint length);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern bool GetLogicalProcessorInformationEx(
            int relationshipType, IntPtr buffer, ref uint returnedLength);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern bool QueryInformationJobObject(
            IntPtr job, int infoClass,
            out JOBOBJECT_EXTENDED_LIMIT_INFORMATION info, uint length,
            IntPtr returnedLength);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern bool QueryInformationJobObject(
            IntPtr job, int infoClass,
            out JOBOBJECT_CPU_RATE_CONTROL_INFORMATION info, uint length,
            IntPtr returnedLength);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern bool QueryInformationJobObject(
            IntPtr job, int infoClass,
            out JOBOBJECT_BASIC_ACCOUNTING_INFORMATION info, uint length,
            IntPtr returnedLength);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern bool AssignProcessToJobObject(IntPtr job, IntPtr process);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern bool TerminateJobObject(IntPtr job, uint exitCode);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern bool TerminateProcess(IntPtr process, uint exitCode);

        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        internal static extern IntPtr CreateFileW(
            string name, uint access, uint share, ref SECURITY_ATTRIBUTES attributes,
            uint creation, uint flags, IntPtr templateFile);

        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        internal static extern bool CreateProcessW(
            string applicationName, StringBuilder commandLine,
            IntPtr processAttributes, IntPtr threadAttributes,
            bool inheritHandles, uint creationFlags, IntPtr environment,
            string currentDirectory, ref STARTUPINFO startupInfo,
            out PROCESS_INFORMATION processInformation);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern bool SetPriorityClass(IntPtr process, uint priorityClass);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern bool SetProcessAffinityMask(IntPtr process, UIntPtr mask);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern uint ResumeThread(IntPtr thread);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern uint WaitForSingleObject(IntPtr handle, uint milliseconds);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern bool GetExitCodeProcess(IntPtr process, out uint exitCode);

        [DllImport("kernel32.dll", SetLastError = true)]
        internal static extern bool CloseHandle(IntPtr handle);

        internal static void ThrowIfFalse(bool result, string operation)
        {
            if (!result)
            {
                throw new Win32Exception(Marshal.GetLastWin32Error(), operation);
            }
        }
    }

    public static class JobLauncher
    {
        private static int PopCount(ulong value)
        {
            int count = 0;
            while (value != 0)
            {
                value &= value - 1;
                ++count;
            }
            return count;
        }

        private static ulong SelectDefaultAffinity(out int physicalCoreCount)
        {
            if (IntPtr.Size != 8)
            {
                throw new PlatformNotSupportedException(
                    "processor-group topology selection requires 64-bit launcher");
            }
            const int corePayloadGroupCountOffset = 8 + 22;
            const int firstGroupAffinityOffset = 32;
            const int groupAffinitySize = 16;
            uint length = 0;
            NativeMethods.GetLogicalProcessorInformationEx(
                NativeMethods.RelationProcessorCore, IntPtr.Zero, ref length);
            int error = Marshal.GetLastWin32Error();
            if (length == 0 ||
                error != NativeMethods.ERROR_INSUFFICIENT_BUFFER)
            {
                throw new Win32Exception(
                    error, "GetLogicalProcessorInformationEx(size)");
            }
            IntPtr buffer = Marshal.AllocHGlobal((int)length);
            try
            {
                uint queriedLength = length;
                NativeMethods.ThrowIfFalse(
                    NativeMethods.GetLogicalProcessorInformationEx(
                        NativeMethods.RelationProcessorCore, buffer,
                        ref queriedLength),
                    "GetLogicalProcessorInformationEx(core topology)");
                var choices = new System.Collections.Generic.List<ulong>();
                int offset = 0;
                while (offset + 32 <= queriedLength)
                {
                    int relationship = Marshal.ReadInt32(buffer, offset);
                    int size = Marshal.ReadInt32(buffer, offset + 4);
                    if (size < 8 || offset + size > queriedLength)
                    {
                        throw new InvalidOperationException(
                            "invalid processor-core topology record");
                    }
                    if (relationship ==
                        NativeMethods.RelationProcessorCore)
                    {
                        int groupCount = Marshal.ReadInt16(
                            buffer, offset + corePayloadGroupCountOffset);
                        for (int groupIndex = 0;
                             groupIndex < groupCount; ++groupIndex)
                        {
                            int affinityOffset =
                                offset + firstGroupAffinityOffset +
                                groupIndex * groupAffinitySize;
                            if (affinityOffset + groupAffinitySize >
                                offset + size)
                            {
                                break;
                            }
                            int group = Marshal.ReadInt16(
                                buffer, affinityOffset + 8);
                            if (group != 0)
                            {
                                continue;
                            }
                            ulong mask = (ulong)Marshal.ReadInt64(
                                buffer, affinityOffset);
                            if (mask != 0)
                            {
                                int highest = 63;
                                while ((mask & (1UL << highest)) == 0)
                                {
                                    --highest;
                                }
                                choices.Add(1UL << highest);
                            }
                        }
                    }
                    offset += size;
                }
                choices.Sort();
                choices.Reverse();
                if (choices.Count < 2)
                {
                    throw new InvalidOperationException(
                        "two physical processor cores were not found in group 0");
                }
                physicalCoreCount = 2;
                return choices[0] | choices[1];
            }
            finally
            {
                Marshal.FreeHGlobal(buffer);
            }
        }

        private static string QuoteArgument(string value)
        {
            if (value.Length != 0 &&
                value.IndexOfAny(new[] { ' ', '\t', '\n', '"' }) < 0)
            {
                return value;
            }
            var output = new StringBuilder("\"");
            int backslashes = 0;
            foreach (char ch in value)
            {
                if (ch == '\\')
                {
                    ++backslashes;
                }
                else if (ch == '"')
                {
                    output.Append('\\', backslashes * 2 + 1);
                    output.Append('"');
                    backslashes = 0;
                }
                else
                {
                    output.Append('\\', backslashes);
                    backslashes = 0;
                    output.Append(ch);
                }
            }
            output.Append('\\', backslashes * 2);
            output.Append('"');
            return output.ToString();
        }

        private static string BuildCommandLine(string file, string[] arguments)
        {
            var command = new StringBuilder(QuoteArgument(file));
            foreach (string argument in arguments)
            {
                command.Append(' ').
                    Append(QuoteArgument(argument ?? string.Empty));
            }
            return command.ToString();
        }

        public static int Run(
            string file, string[] arguments, string workingDirectory,
            bool affinityMode, int cpuRatePercent, ulong affinityMask,
            bool backgroundConsole, string stdoutPath, string stderrPath)
        {
            IntPtr job = IntPtr.Zero;
            IntPtr process = IntPtr.Zero;
            IntPtr thread = IntPtr.Zero;
            IntPtr input = IntPtr.Zero;
            IntPtr output = IntPtr.Zero;
            IntPtr error = IntPtr.Zero;
            NativeMethods.PROCESS_INFORMATION processInfo = default;
            var sec = new NativeMethods.SECURITY_ATTRIBUTES
            {
                nLength = Marshal.SizeOf<NativeMethods.SECURITY_ATTRIBUTES>(),
                bInheritHandle = true
            };
            var timer = Stopwatch.StartNew();
            try
            {
                Directory.CreateDirectory(Path.GetDirectoryName(stdoutPath));
                Directory.CreateDirectory(Path.GetDirectoryName(stderrPath));
                input = NativeMethods.CreateFileW(
                    "NUL", NativeMethods.GENERIC_READ,
                    NativeMethods.FILE_SHARE_READ | NativeMethods.FILE_SHARE_WRITE,
                    ref sec, NativeMethods.OPEN_EXISTING,
                    NativeMethods.FILE_ATTRIBUTE_NORMAL, IntPtr.Zero);
                output = NativeMethods.CreateFileW(
                    stdoutPath, NativeMethods.GENERIC_WRITE,
                    NativeMethods.FILE_SHARE_READ | NativeMethods.FILE_SHARE_WRITE,
                    ref sec, NativeMethods.CREATE_ALWAYS,
                    NativeMethods.FILE_ATTRIBUTE_NORMAL, IntPtr.Zero);
                error = NativeMethods.CreateFileW(
                    stderrPath, NativeMethods.GENERIC_WRITE,
                    NativeMethods.FILE_SHARE_READ | NativeMethods.FILE_SHARE_WRITE,
                    ref sec, NativeMethods.CREATE_ALWAYS,
                    NativeMethods.FILE_ATTRIBUTE_NORMAL, IntPtr.Zero);
                if (input == new IntPtr(-1) || output == new IntPtr(-1) ||
                    error == new IntPtr(-1))
                {
                    throw new Win32Exception(
                        Marshal.GetLastWin32Error(), "CreateFileW output capture");
                }

                job = NativeMethods.CreateJobObjectW(IntPtr.Zero, null);
                if (job == IntPtr.Zero)
                {
                    throw new Win32Exception(
                        Marshal.GetLastWin32Error(), "CreateJobObjectW");
                }

                ulong selectedAffinity = affinityMask;
                int physicalCoreCount = 0;
                if (affinityMode)
                {
                    if (selectedAffinity == 0)
                    {
                        selectedAffinity =
                            SelectDefaultAffinity(out physicalCoreCount);
                    }
                    else
                    {
                        physicalCoreCount = 2;
                    }
                    if (PopCount(selectedAffinity) != 2)
                    {
                        throw new ArgumentException(
                            "affinity mode requires exactly two logical processors");
                    }
                }

                var limits = new NativeMethods.JOBOBJECT_EXTENDED_LIMIT_INFORMATION();
                limits.BasicLimitInformation.LimitFlags =
                    NativeMethods.JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
                if (affinityMode || selectedAffinity != 0)
                {
                    limits.BasicLimitInformation.LimitFlags |=
                        NativeMethods.JOB_OBJECT_LIMIT_AFFINITY;
                    limits.BasicLimitInformation.Affinity =
                        new UIntPtr(selectedAffinity);
                }
                IntPtr limitPointer = Marshal.AllocHGlobal(
                    Marshal.SizeOf<
                        NativeMethods.JOBOBJECT_EXTENDED_LIMIT_INFORMATION>());
                try
                {
                    Marshal.StructureToPtr(limits, limitPointer, false);
                    NativeMethods.ThrowIfFalse(
                        NativeMethods.SetInformationJobObject(
                            job, NativeMethods.JobObjectExtendedLimitInformation,
                            limitPointer,
                            (uint)Marshal.SizeOf<
                                NativeMethods.JOBOBJECT_EXTENDED_LIMIT_INFORMATION>()),
                        "SetInformationJobObject(kill-on-close)");
                }
                finally
                {
                    Marshal.FreeHGlobal(limitPointer);
                }

                if (!affinityMode)
                {
                    var cpu =
                        new NativeMethods.JOBOBJECT_CPU_RATE_CONTROL_INFORMATION();
                    cpu.ControlFlags =
                        NativeMethods.JOB_OBJECT_CPU_RATE_CONTROL_ENABLE |
                        NativeMethods.JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP;
                    cpu.CpuRate = (uint)(cpuRatePercent * 100);
                    IntPtr cpuPointer = Marshal.AllocHGlobal(
                        Marshal.SizeOf<
                            NativeMethods.JOBOBJECT_CPU_RATE_CONTROL_INFORMATION>());
                    try
                    {
                        Marshal.StructureToPtr(cpu, cpuPointer, false);
                        NativeMethods.ThrowIfFalse(
                            NativeMethods.SetInformationJobObject(
                                job,
                                NativeMethods.JobObjectCpuRateControlInformation,
                                cpuPointer,
                                (uint)Marshal.SizeOf<
                                    NativeMethods.JOBOBJECT_CPU_RATE_CONTROL_INFORMATION>()),
                            "SetInformationJobObject(CPU hard cap)");
                    }
                    finally
                    {
                        Marshal.FreeHGlobal(cpuPointer);
                    }
                }

                var startup = new NativeMethods.STARTUPINFO();
                startup.cb = Marshal.SizeOf<NativeMethods.STARTUPINFO>();
                startup.dwFlags = (int)NativeMethods.STARTF_USESTDHANDLES;
                startup.hStdInput = input;
                startup.hStdOutput = output;
                startup.hStdError = error;
                var commandLine = new StringBuilder(
                    BuildCommandLine(file, arguments));
                uint creationFlags =
                    NativeMethods.CREATE_SUSPENDED |
                    NativeMethods.CREATE_UNICODE_ENVIRONMENT;
                if (backgroundConsole)
                {
                    creationFlags |= NativeMethods.CREATE_NO_WINDOW;
                }
                NativeMethods.ThrowIfFalse(
                    NativeMethods.CreateProcessW(
                        file, commandLine, IntPtr.Zero, IntPtr.Zero, true,
                        creationFlags,
                        IntPtr.Zero, workingDirectory, ref startup,
                        out processInfo),
                    "CreateProcessW(CREATE_SUSPENDED)");
                process = processInfo.hProcess;
                thread = processInfo.hThread;

                NativeMethods.ThrowIfFalse(
                    NativeMethods.AssignProcessToJobObject(job, process),
                    "AssignProcessToJobObject (nested job unsupported)");
                NativeMethods.ThrowIfFalse(
                    NativeMethods.SetPriorityClass(
                        process, NativeMethods.BELOW_NORMAL_PRIORITY_CLASS),
                    "SetPriorityClass(BelowNormal)");
                if (!affinityMode && selectedAffinity != 0)
                {
                    NativeMethods.ThrowIfFalse(
                        NativeMethods.SetProcessAffinityMask(
                            process, new UIntPtr(selectedAffinity)),
                        "SetProcessAffinityMask");
                }

                NativeMethods.JOBOBJECT_EXTENDED_LIMIT_INFORMATION verifiedLimits;
                NativeMethods.ThrowIfFalse(
                    NativeMethods.QueryInformationJobObject(
                        job, NativeMethods.JobObjectExtendedLimitInformation,
                        out verifiedLimits,
                        (uint)Marshal.SizeOf<
                            NativeMethods.JOBOBJECT_EXTENDED_LIMIT_INFORMATION>(),
                        IntPtr.Zero),
                    "QueryInformationJobObject(kill-on-close)");
                if ((verifiedLimits.BasicLimitInformation.LimitFlags &
                     NativeMethods.JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE) == 0)
                {
                    throw new InvalidOperationException(
                        "Job Object kill-on-close verification mismatched");
                }
                Console.Error.WriteLine(
                    "job lifetime verified: kill-on-close=yes");

                if (affinityMode)
                {
                    ulong queriedAffinity =
                        (ulong)verifiedLimits.BasicLimitInformation
                            .Affinity.ToUInt64();
                    if ((verifiedLimits.BasicLimitInformation.LimitFlags &
                         NativeMethods.JOB_OBJECT_LIMIT_AFFINITY) == 0 ||
                        queriedAffinity != selectedAffinity ||
                        PopCount(queriedAffinity) != 2)
                    {
                        throw new InvalidOperationException(
                            "Job Object affinity verification mismatched");
                    }
                    Console.Error.WriteLine(String.Format(
                        "job affinity verified: mode=affinity mask=0x{0:X} " +
                        "logical_cpus=2 physical_cores={1}",
                        queriedAffinity, physicalCoreCount));
                }
                else
                {
                    NativeMethods.JOBOBJECT_CPU_RATE_CONTROL_INFORMATION verifiedCpu;
                    NativeMethods.ThrowIfFalse(
                        NativeMethods.QueryInformationJobObject(
                            job, NativeMethods.JobObjectCpuRateControlInformation,
                            out verifiedCpu,
                            (uint)Marshal.SizeOf<
                                NativeMethods.JOBOBJECT_CPU_RATE_CONTROL_INFORMATION>(),
                            IntPtr.Zero),
                        "QueryInformationJobObject(CPU hard cap)");
                    uint requiredFlags =
                        NativeMethods.JOB_OBJECT_CPU_RATE_CONTROL_ENABLE |
                        NativeMethods.JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP;
                    if ((verifiedCpu.ControlFlags & requiredFlags) !=
                            requiredFlags ||
                        verifiedCpu.CpuRate != (uint)(cpuRatePercent * 100))
                    {
                        throw new InvalidOperationException(
                            "Job Object CPU hard-cap verification mismatched");
                    }
                    Console.Error.WriteLine(String.Format(
                        "job cap verified: mode=rate hard=yes CpuRate={0} " +
                        "({1:0.00}% of system CPU)",
                        verifiedCpu.CpuRate, verifiedCpu.CpuRate / 100.0));
                }

                if (NativeMethods.ResumeThread(thread) == 0xFFFFFFFF)
                {
                    throw new Win32Exception(
                        Marshal.GetLastWin32Error(), "ResumeThread");
                }

                uint wait = NativeMethods.WaitForSingleObject(process, 0xFFFFFFFF);
                if (wait == NativeMethods.WAIT_FAILED)
                {
                    throw new Win32Exception(
                        Marshal.GetLastWin32Error(), "WaitForSingleObject");
                }
                uint exitCode;
                NativeMethods.ThrowIfFalse(
                    NativeMethods.GetExitCodeProcess(process, out exitCode),
                    "GetExitCodeProcess");
                timer.Stop();

                NativeMethods.JOBOBJECT_BASIC_ACCOUNTING_INFORMATION accounting;
                NativeMethods.ThrowIfFalse(
                    NativeMethods.QueryInformationJobObject(
                        job, NativeMethods.JobObjectBasicAccountingInformation,
                        out accounting,
                        (uint)Marshal.SizeOf<
                            NativeMethods.JOBOBJECT_BASIC_ACCOUNTING_INFORMATION>(),
                        IntPtr.Zero),
                    "QueryInformationJobObject(accounting)");
                double usedCpuSeconds =
                    (accounting.TotalUserTime + accounting.TotalKernelTime) /
                    10_000_000.0;
                double wallSeconds = Math.Max(timer.Elapsed.TotalSeconds, 0.001);
                double normalized =
                    usedCpuSeconds * 100.0 / wallSeconds /
                    Math.Max(Environment.ProcessorCount, 1);
                Console.Error.WriteLine(String.Format(
                    "job accounting: wall_s={0:0.000} cpu_s={1:0.000} " +
                    "normalized_system_cpu={2:0.00}% logical_cpus={3}",
                    wallSeconds, usedCpuSeconds, normalized,
                    Environment.ProcessorCount) +
                    String.Format(
                        " total_processes={0} active_processes={1}",
                        accounting.TotalProcesses, accounting.ActiveProcesses));

                NativeMethods.CloseHandle(output);
                output = IntPtr.Zero;
                NativeMethods.CloseHandle(error);
                error = IntPtr.Zero;
                Console.Out.Write(File.ReadAllText(stdoutPath));
                Console.Error.Write(File.ReadAllText(stderrPath));
                return unchecked((int)exitCode);
            }
            catch
            {
                if (job != IntPtr.Zero)
                {
                    NativeMethods.TerminateJobObject(job, 0xE0000001);
                }
                if (process != IntPtr.Zero)
                {
                    NativeMethods.TerminateProcess(process, 0xE0000001);
                }
                throw;
            }
            finally
            {
                if (output != IntPtr.Zero) NativeMethods.CloseHandle(output);
                if (error != IntPtr.Zero) NativeMethods.CloseHandle(error);
                if (input != IntPtr.Zero) NativeMethods.CloseHandle(input);
                if (thread != IntPtr.Zero) NativeMethods.CloseHandle(thread);
                if (process != IntPtr.Zero) NativeMethods.CloseHandle(process);
                if (job != IntPtr.Zero) NativeMethods.CloseHandle(job);
            }
        }
    }
}
'@

$exitCode = [Azahar360Launcher.JobLauncher]::Run(
    $file,
    [string[]]$ArgumentList,
    $working,
    ($Mode -eq "Affinity"),
    $CpuRatePercent,
    [uint64]$AffinityMask,
    [bool]$BackgroundConsole,
    [IO.Path]::GetFullPath($StdoutPath),
    [IO.Path]::GetFullPath($StderrPath)
)
Write-Host "job launcher: exit=$exitCode stdout=$StdoutPath stderr=$StderrPath"
exit $exitCode
