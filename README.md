# SkyrimSE-SimpleProjectileBlock

Simple projectile blocking and reflection for Skyrim SE.

## Requirements

### Runtime
- Skyrim Special Edition (1.6.x+)
- [SKSE64](https://skse.silverlock.org/)
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444)

### Building from Source
- **Visual Studio 2022** with "Desktop development with C++" workload
- **CMake 3.21+** (add to PATH)
- **vcpkg** (set `VCPKG_ROOT` environment variable to vcpkg install path)
- **MSVC Toolset** v14.43+ (included with VS2022)

## Building

1. Clone the repository:
   ```
   git clone https://github.com/DCCStudios/SkyrimSE-SimpleProjectileBlock.git
   cd SkyrimSE-SimpleProjectileBlock
   ```

2. Configure with CMake:
   ```
   cmake --preset release
   ```

3. Build:
   ```
   cmake --build build/release --config Release
   ```

4. The compiled plugin will be in `Compile/SKSE/Plugins/`.

## Configuration

Edit `Data/SKSE/Plugins/SimpleProjectileBlock.ini` to customize settings.

## License

MIT License
