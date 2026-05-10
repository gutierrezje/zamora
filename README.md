# zamora

GPU-rendered, macOS-native code editor engine.

## Build

Configure and build with presets:

```bash
cmake --preset debug
cmake --build --preset debug
```

Sanitized debug build:

```bash
cmake --preset debug-sanitize
cmake --build --preset debug-sanitize
```

Release build:

```bash
cmake --preset release
cmake --build --preset release
```

Run tests:

```bash
ctest --preset debug
```

