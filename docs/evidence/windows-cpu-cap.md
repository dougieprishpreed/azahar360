# Windows CPU Cap Evidence

The mandatory launcher creates a child with `CREATE_SUSPENDED`, creates an
unnamed Job Object with `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`, configures
`JOB_OBJECT_CPU_RATE_CONTROL_ENABLE | JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP`
with `CpuRate=2000` (20%), assigns the suspended root, applies BelowNormal
priority, queries the settings, resumes, and waits on the same process handle.

Host validation results:

| Fixture | Result |
|---|---|
| Existing `azahar360_windows.exe --help` | Exit 0; kill-on-close yes; hard cap yes; `CpuRate=2000`; short normalized sample 10.85% |
| `cmd.exe -> child.exe --help` at a path containing spaces | Exit 0; three total processes; one active before final job close; normalized sample 4.55% |
| Post-fixture process check | No task processes remained |

The first capped integration build was exec session `7805`. Although its test
stage later failed on a new test's dependency interfaces, the Windows target
linked successfully. Measured job accounting was 135.516 seconds wall,
226.406 CPU seconds, 13.92% normalized across 12 logical CPUs, 273 total
processes, and one active process before final job close.

The 20% cap bounds resource use. It does not establish Xbox 360 feasibility,
and it can reduce software-rendered throughput.
