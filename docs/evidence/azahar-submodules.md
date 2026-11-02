# Azahar Patch-Queue Provenance

- Azahar pin: `e3c916e41a36ae19f7daa8a98e05492873944071`
- Verified initialized repositories: `37`
- Each initialized submodule HEAD was compared with its recorded gitlink.
- Every queue patch was applied to a clean archive of its owning repository before comparison.

## Repositories

| Path | Commit |
|---|---|
| `external/azahar` | `e3c916e41a36ae19f7daa8a98e05492873944071` |
| `dist/compatibility_list` | `d282515cd6a66b694ac0657eef250c24b7410495` |
| `externals/boost` | `6a85c3100499e886e11c87a5c2109eedacea0a61` |
| `externals/catch2` | `914aeecfe23b1e16af6ea675a4fb5dbd5a5b8d0a` |
| `externals/cpp-jwt` | `4a970bc302d671476122cbc6b43cc89fbf4a96ec` |
| `externals/cryptopp` | `8d92d788421483a43e09acf1cd4a2861cb2b8cab` |
| `externals/cubeb` | `dcd7cddafa4b95776cf5d117549ad58e17f23764` |
| `externals/dds-ktx` | `c3ca8febc2457ab5c581604f3236a8a511fc2e45` |
| `externals/discord-rpc` | `049826c3f42875c2f9599552f425e76435789cc7` |
| `externals/dllwalker` | `2f8b349c26832cae612aa7082154c0697a9cbc8e` |
| `externals/dynarmic` | `a46601580d5512d324104f985b5f0209dc980ddc` |
| `externals/enet` | `2662c0de09e36f2a2030ccc2c528a3e4c9e8138a` |
| `externals/faad2/faad2` | `216f00e8ddba6f2c64caf481a04f1ddd78b93e78` |
| `externals/fmt` | `e424e3f2e607da02742f73db84873b8084fc714c` |
| `externals/glslang` | `fc9889c889561c5882e83819dcaffef5ed45529b` |
| `externals/inih/inih` | `5cc5e2c24642513aaa5b19126aad42d0e4e0923e` |
| `externals/libadrenotools` | `8fae8ce254dfc1344527e05301e43f37dea2df80` |
| `externals/libressl` | `88b8e41b71099fabc57813bc06d8bc1aba050a19` |
| `externals/libretro-common/libretro-common` | `7fc7feeddca391be65c94e6541381467684b814d` |
| `externals/libusb/libusb` | `d52e355daa09f17ce64819122cb067b8a2ee0d4b` |
| `externals/libyuv` | `6f729fbe658a40dfd993fa8b22bd612bb17cde5c` |
| `externals/lodepng/lodepng` | `0b1d9ccfc2093e5d6620cd9a11d03ee6ff6705f5` |
| `externals/microtar` | `5c8004c333ee227549dea21d8d48f775a91fc70f` |
| `externals/nihstro` | `f4d8659decbfe5d234f04134b5002b82dc515a44` |
| `externals/oaknut` | `6b1d57ea7ed4882d32a91eeaa6557b0ecb4da152` |
| `externals/openal-soft` | `e399840fc6aba5f7bc3f0633e8ff10bba0640906` |
| `externals/sdl2/SDL` | `5d249570393f7a37e037abf22cd6012a4cc56a71` |
| `externals/sirit/sirit` | `37d49d2aa4c0a62f872720d6e5f2eaf90b2c95fa` |
| `externals/soundtouch` | `9ef8458d8561d9471dd20e9619e3be4cfe564796` |
| `externals/spirv-headers` | `aa6cef192b8e693916eb713e7a9ccadf06062ceb` |
| `externals/spirv-tools` | `a62abcb402009b9ca5975e6167c09f237f630e0e` |
| `externals/teakra` | `3d697a18df504f4677b65129d9ab14c7c597e3eb` |
| `externals/vma` | `c788c52156f3ef7bc7ab769cb03c110a53ac8fcb` |
| `externals/vulkan-headers` | `409c16be502e39fe70dd6fe2d9ad4842ef2c9a53` |
| `externals/xbyak` | `0d67fd1530016b7c56f3cd74b3fca920f4c3e2b4` |
| `externals/xxHash` | `e626a72bc2321cd320e953a0ccf1584cad60f363` |
| `externals/zstd` | `f8745da6ff1ad1e7bab384bd1f9d742439278e99` |

## Patch Queue

| Patch | Target | SHA-256 |
|---|---|---|
| `0001-generic-arch.patch` | `external/azahar` | `BE8766495EDD02BC8307FD7A377A2670E7EA99E698221227576C7310B6B23E4E` |
| `0002-libretro-native-xrgb.patch` | `external/azahar` | `2E287C60CFD60A96177454CFFB08B21ACF8843FF96A325C6F4CA046C26B64CCA` |
| `0003-ncch-le-fields.patch` | `external/azahar` | `264AC0987C434DC20BE2CFF616F002444A50CBE6852236F705B92FB8C2C7FA6C` |
| `0004-nested-source-root.patch` | `external/azahar` | `C9E40F0EF9C391ACB965A8E5D833EA741D507040126E16999B87528B0D465FEE` |
| `0005-msvc-input-warning.patch` | `external/azahar` | `49B429F5AD2D6BA594D1E6C8013063AB3226409D74B87BDB01DD366D715CAB3F` |
| `0006-software-worker-cap.patch` | `external/azahar` | `0BC106385D313584A2D84AB98B778C7443166DDEB0BA5472285BF8852C27C742` |
| `0007-profile.patch` | `external/azahar` | `E41CEE0445FF86D5C76890EB23685324C42DDAD9DDE6C0B7D876C7B9CBB1B14D` |
| `0008-raster-banding.patch` | `external/azahar` | `C6CF841FB02B4B75F145AEA1BA5328E5C34C0782FF2D25E33E76B1F9CD1D3FC7` |
| `0009-v1-census.patch` | `external/azahar` | `153E4B07F42408D90E29DC5C9F7AB3726CBD1A9ED0BF2889A1F4BAC3D3AC3486` |
| `0010-pica-and-gsp-byte-order.patch` | `external/azahar` | `FC240FEB07E95956FB4E76D81929BADD83F38F169648E8489752C9A5926A716A` |
| `0011-wire-enums-and-dsp-memory.patch` | `external/azahar` | `4D5857DA9CAE4E99F0AFAAF4853FEE0FB2E9B4867D3C49F86345C77E2609E584` |
| `0012-portability-helpers.patch` | `external/azahar` | `88865C1D6CE054C6334913925153A091FB50C5C32874FF452C8EBFB3F392C2CB` |
| `0013-offline-network-profile.patch` | `external/azahar` | `BB9F871DE9976D0FEE67FCD15234C164D6337F646C9B3C5E3B3081E061560051` |
| `0014-network-capability-guards.patch` | `external/azahar` | `994AF42142E0DD6CE2087DF54BE12A49D9E1CEF1BB2E2329043278A89A32478E` |
| `0015-ipc-result-native-unions.patch` | `external/azahar` | `C2AE8E98CCAFB97C1150E4DA949884E67DC2894C4C3064C59AF1B72AA458DCC5` |
| `0016-hle-boot-frame-input-le.patch` | `external/azahar` | `F4D017D15DB9CFBACB68AB441084DE6EC3126AFA544B08B358ABDB486218EFD6` |
| `externals/enet/0001-capability-fallbacks.patch` | `externals/enet` | `A0BBE456397BAD49A2D38ADF0EEB90A305637D93D783D0929AD1718F874C0512` |
| `externals/libressl/0001-syslog-feature-guard.patch` | `externals/libressl` | `D134C95493D0BFB7D2545C426E10A2C7A7D034720B9DAF25F4AFE61E8168C69A` |
