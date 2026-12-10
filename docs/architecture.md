# LibreGecko — Architecture & Portability Notes

## Platform & Engine Boundaries

The platform layer handles file access, clocks and sleep, window events, logical action sampling, presentation, and audio output. The engine receives held actions, menu direction, text, and focus. SDL2 is shared by desktop Windows, Linux, macOS, Android, and WebAssembly; the legacy Win32/GDI fallback, UWP, Dreamcast, and headless `NULL` have separate backends.

- **Asset I/O:** The asset API is read-only and uses unsigned 32-bit archive sizes and offsets, with signed 64-bit seek distances for absolute and relative positioning. All backends retain the archive's below-4-GiB file-position limit. SDL2 and NULL share the same regular-file asset reader, with ASCII case fallback on the filename.
- **Audio & Threads:** DirectSound types and buffer-loss recovery are confined to the Windows backend. The sound worker uses a native procedure through the thread connector rather than a Windows thread-entry signature.
- **Engine Ownership:** The recovered engine owns the game loop, scheduler, tracked allocation, draw lists, and audio cue and refill order. The configured renderer consumes the draw lists; the platform handles presentation.
- **Movie Playback:** The video connector delegates to a bound platform movie player first, then to FFmpeg if built in and a display is bound. With neither available, it reports playback unavailable. See [retail movie files](building.md#required-retail-game-files) for the AVI paths and the Dreamcast format.

## Native-Width & Alignment Portability

### Parallax, GLOB, and Background Traversal
- Parallax scrolling and background animation traversal use bytewise little-endian reads and writes of packed records, not aligned native overlays.
- Parallax archives hold native sector pointers outside the asset, and object work slots hold cache IDs instead of pointers.
- GLOB animations, frames, and extras live in owned native records with shared frame identities and unchanged packed links; archive-sector release reclaims those records.
- Background rendering uses the native graph.
- Parallax and background traversal use explicit modular 32-bit arithmetic and sign-extending shifts rather than signed overflow or compiler-specific shifts.

### Script Runtime
- Native script dispatch uses a typed 86-entry function-pointer table. All entries have the same cursor/object signature; cursors no longer pass through integers. Invalid or missing entries report a fatal script error.
- Return addresses live in native runtime records rather than the recovered integer state slots, survive delayed nested calls, and are reclaimed on return or tracked-memory shutdown.
- Numeric script opcodes use a native-tested, explicit 32-bit arithmetic dispatcher, preserving recovered flag behavior without signed overflow or high-bit signed casts.
- Field-add/subtract callbacks read fixed-width runtime scalar words without alignment requirements or pointer-array casts.
- Level-status lookup uses its native byte array and rejects out-of-range indices explicitly.
- Field remainder, draw flags, and signed event-halfword decoding use explicit scalar semantics; invalid remainder operands report fatal script errors.
- Frame-selection callbacks store fixed-width words bytewise, including at odd addresses.

### Archives, Caches, VRAM, and Palettes
- List records use three native pointers; their remaining entity consumers still retain legacy object offsets.
- Image-cache storage is separate from the guarded linked draw-cache layout, and both extra resolvers share explicitly defined material/UV arithmetic.
- Sector tables contain byte-buffer pointers, never integer-buffer stand-ins. Block-count arithmetic avoids signed overflow.
- Archive metadata retains high-bit sizes and offsets; reads reject cursor overflow before touching data and skip zero-byte pointer arithmetic.
- Image and palette cache allocation, reuse, eviction, clearing, and release use native cache records and bytewise packed owner headers.
- Image-slot release uses bytewise slot decoding and native owner clearing. Texture rectangle allocation and eviction share `Rect16`, with defined 16-bit cursor wrapping.
- The image decoder uses native byte cursors and copies serialized payloads without aligned word overlays; its output/control bounds are checked, though its interface lacks a source length.
- Deferred VRAM uploads live separately from guarded graphics storage and explicitly distinguish native pixels from little-endian image pixels, keeping native pointers in alignment-safe arena records.
- Software tile-list links are word offsets in the draw arena rather than native addresses. Draw packets and texture scratch space use the same checked arena reservation helper.
- The port skips the parallel CEL list that the retail Windows renderer never submitted, while keeping the existing software packet positions and frame order.
- Palette selection and all sprite, terrain, font, and background callers explicitly distinguish little-endian asset colors from native runtime colors without copying them early.
- Palette adjustment decodes packed colors bytewise, emits native colors, initializes HSV state, and uses defined 32-bit arithmetic. Its four-byte cache header remains little-endian; shared runtime palettes initialize that header explicitly.

### Objects, Sprites, Sound, and Music
- Object-introduction trackers store native byte pointers and typed callbacks, with fixed-width scalar state and native-sized allocation. Immediate and spatial introduction decode packed entries bytewise and use defined coordinate wrapping.
- Pause-time framebuffer clearing uses a native byte cursor and preserves row padding, pause guards, and the AVI branch.
- Positional sound reads fixed-width runtime coordinates bytewise and defines camera/volume arithmetic; its callers share a neutral native-pointer interface.
- Music stream cursors and byte counts share 32-bit declarations, with signed 32-bit loop offsets/volume and a native file pointer.
- The primary sprite submitter takes a native palette pointer, decodes odd-address sprite records bytewise, follows native cache links, and constructs numeric packet fields without pointer truncation or halfword overlays. Its flat/flip packet expectations were checked against the preceding 32-bit submitter before replacement.
- Port-owned sources no longer use x86 calling-convention attributes.

### Remaining Legacy Areas
- Other recovered object fields, object slots, and the script work register still retain legacy 32-bit pointer assumptions.
- Entity frame lookup, native object layout, entity construction, packed property-pointer relocation, remaining legacy entity/animation palette builders, and other transformed-sprite/entity frame readers remain separate work.
- Several downstream sprite packet consumers retain legacy aligned readers and the draw-cache size guard.
- Remaining staged translations still need auditing for x86 calling-convention attributes.
- A successful compilation audit alone does not establish runtime layout, calling-signature, or endian independence. Use the [component and retail fixtures](testing.md) to check behavior separately.

## Scope & Snapshot Substitutions

- The `gex_recovered` archive alone is not executable; launchers link it with a platform backend and load retail tables and assets at runtime.
- The snapshot declares but does not define the opaque 8-bit sprite routine (`004457b0`); the port builds a restored historical decompilation attempt in its place.
- The port corrects the recovered blended 4-bit sprite kernel (`00445ca0`) to match original packed-nibble, clipping, and half-blending behavior.
- The port corrects left clipping and row-state updates in the blended direct-color kernel (`00446430`).
- The archive does not include substitutes for the three CRT routines.
