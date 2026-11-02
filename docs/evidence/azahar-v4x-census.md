# Azahar V4X Shader Census

Status: **first real V4X rejection classified; renderer implementation pending.**

The corrected 180-frame retail boot was run with `AZAHAR360_CENSUS` pointing
under ignored `build/`. The census used the same Vulkan renderer profile flags
as the in-tree pipeline cache, including `has_separable_shaders=true`. Generated
files are upstream GLSL bodies that require the producer's upstream
`#version 450`/Vulkan input-location prologue before standalone compilation.

## Aggregate

- Unique fragment configurations: 3
- Fragment draw observations: 851
- Lighting enabled: 0
- Lighting LUTs enabled: 0
- Fog enabled: 0
- Procedural texture enabled: 0
- Shadow decode enabled: 0
- Logical operation: `Copy` on all 851 observations
- Alpha blending: enabled on all 851 observations
- RGB and alpha equation: `Add`
- RGB and alpha factors: source alpha / one-minus-source alpha
- TEV stages: 6 in every observed fragment configuration
- Alpha-test compare value: `Always` in the observed configuration

## Vertex Programs

- Unique vertex configuration: 1
- Draw observations: 851
- Program size: 428 words
- Observed control-flow surface: `CALL`, `LOOP`, `JMPC`/`JMPU`, and relative
  addressing are all present.

The vertex result is a direct V4X translation risk. The fragment boot scene is
comparatively simple, so it does not represent the in-level shadow, fog,
lighting-LUT and procedural-texture feature frequencies needed for the final
renderer decision.

## Windows GL World 1-1 Corpus

Run `exec71024` used the Windows GL iteration backend, `ARM_DynCom`, OpenGL,
Old 3DS, CPU vertex shading (`use_hw_shader=disabled`), and the verified
two-physical-core affinity Job Object. It launched from the game save, replayed
the opening, entered World 1-1, held a 120-frame idle segment, held the stick
for 120 frames, performed a jump, and continued profiling to frame 5200.

This is a **broad boot, navigation, and gameplay run**, not a census reset at
the level boundary. Its aggregate counts therefore include the opening and map
as well as World 1-1. The ignored corpus is:

```text
build/gl-nav-s2/census-inlevel/census.csv
build/gl-nav-s2/census-inlevel/vertex.csv
build/gl-nav-s2/census-inlevel/fs/*.frag
```

Observed aggregate:

- Unique fragment configurations: 395
- Fragment draw observations: 780,614
- Unique vertex programs: 15
- Vertex draw observations: 780,614
- All 15 vertex programs are 428 words and use `CALL`, `JMP`, and relative
  addressing; 4 also use `LOOP`
- Lighting and lighting LUTs: 232 fragment configurations each
- Fog: `None` in 132 configurations and `Fog` in 263
- Procedural texture: 0 configurations
- Shadow decode: 0 configurations
- Requested logic operation: `Copy` in all 395 configurations
- Alpha blending: enabled in 380 configurations
- RGB/alpha equations: `Add` in 391 configurations and `ReverseSubtract` in 4
- TEV stage counts: 0:46, 1:26, 2:24, 3:37, 4:12, 5:89, 6:161
- Alpha test: `Always` in 313 configurations and `GreaterThan` in 82

The in-level corpus exercises lighting, LUTs, fog, multiple blend-factor
combinations, and TEV stage counts through six. It still does not exercise
procedural texture or shadow decode. These counts identify renderer-adaptation
work; they are not V4X acceptance evidence.

## Offline Acceptance

With the host's upstream `#version 450`/Vulkan prologue and the actual
separable-shader profile, all three GLSL bodies compiled to SPIR-V 1.3 using
glslang 15.2. V4X's xost then rejected all three for the same first concrete
class:

```text
gl_FragCoord.zw: the pixel parameters hold no depth (v1)
```

The renderer must therefore transport pixel depth/interpolation state through
vertex/varyings before the corpus can be used to classify later bitwise,
lighting-LUT, shadow, or procedural-texture constraints. The boot corpus does
not itself exercise those features. This is not evidence that the other
issues disappeared.

Host artifacts remain ignored under `build/host-shader-acceptance/`.

Ignored source evidence:

```text
build/windows-retail/census-corrected/census.csv
build/windows-retail/census-corrected/vertex.csv
build/windows-retail/census-corrected/fs/*.frag
```
