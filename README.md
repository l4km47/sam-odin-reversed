# sam-odin

Modernized C++17 / MFC implementation of **Odin3** (`Odin3 v3.14.1_3B_PatcheD.exe`), separating the firmware-flashing protocol engine into a testable static library (`odin_core`) while preserving wire-protocol, TAR/LZ4/PIT format, and Win32 UI parity.

## Architecture

```text
├── CMakeLists.txt              # Root build (odin_core, Odin3, odin_tests)
├── CMakePresets.json           # x64-static and x86-static MSVC + vcpkg presets
├── vcpkg.json                  # Manifest dependencies (zlib, lz4, cryptopp, gtest)
├── Odin3.ini                   # Default runtime configuration
├── docs/
│   └── RECONSTRUCTION_NOTES.md # Original PE32 x86 160-function address mapping
├── src/
│   ├── core/                   # Pure C++17 static library (odin_core)
│   │   ├── DownloadEngine.*    # ODIN/LOKE protocol state machine & TAR/PIT/OCK parser
│   │   ├── GunzipEngine.*      # Thread-safe Gunzip / Unix .Z LZW decompressor
│   │   ├── Lz4Frame.*          # Odin LZ4 frame header & block stream decoder
│   │   ├── ManifestVerifier.*  # RSA-2048 + AES-128-CBC + SHA-256 manifest verifier
│   │   ├── MD5.*               # RFC 1321 MD5 streaming & buffer calculator
│   │   ├── WinSerialTransport.*# Overlapped Win32 COM/USB-CDC ISerialTransport
│   │   ├── ISerialTransport.h  # Transport abstraction (enables mock device testing)
│   │   ├── IOdinObserver.h     # UI/log observer abstraction
│   │   └── Structures.h        # Packed wire/file structs & OdinDownloadConfig
│   └── app/                    # Thin Win32 / MFC frontend (Odin3.exe)
│       ├── Odin3App.*          # Application entry & About/Licenses dialog
│       ├── Odin3Dlg.*          # Main downloader dialog, slots, drag-and-drop, INI
│       ├── GunzipDlg.*         # Modal decompression progress dialog
│       ├── DeviceManager.*     # Registry COM scanner & worker thread coordinator
│       ├── Win32UiObserver.*   # Maps IOdinObserver events to WM_ODIN_* messages
│       └── res/                # Icons, status bitmaps, and arch-neutral manifest
└── tests/                      # GoogleTest unit & mock-serial protocol tests
```

## Prerequisites

- Windows with Visual Studio (MSVC C++17 + MFC components) and CMake 3.20+
- [vcpkg](https://github.com/microsoft/vcpkg) with `VCPKG_ROOT` environment variable set

## Building & Testing

### x64 (Static CRT + MFC)

```powershell
$env:VCPKG_ROOT = "D:\repos\vcpkg"
cmake --preset x64-static
cmake --build --preset x64-static --config Release
ctest --preset x64-static -C Release --output-on-failure
```

### x86 (Static CRT + MFC)

```powershell
$env:VCPKG_ROOT = "D:\repos\vcpkg"
cmake --preset x86-static
cmake --build --preset x86-static --config Release
ctest --preset x86-static -C Release --output-on-failure
```

## Configuration (`Odin3.ini`)

`Odin3.exe` loads `Odin3.ini` from the executable directory (falling back to `.\Odin3.ini`).

| Key | Default | Description |
| :--- | :--- | :--- |
| `[Option] StrictVerification` | `0` | `0` preserves `3B_PatcheD` tolerance for custom/modified packages; `1` enforces RSA-2048/AES-128-CBC manifest signatures and strict `DEVINFO` model/carrier checks. |
| `[Option] PacketSize` | `1048576` | Transfer buffer size in bytes for protocol v2+. |
| `[Option] FactoryResetTime` | `1` | Reboot wait delay in seconds when `F. Reset Time` is enabled. |
| `[Option] Warning` | `1` | Shows account-unlock warning on startup (`1` = enabled). |

## Provenance

See [docs/RECONSTRUCTION_NOTES.md](docs/RECONSTRUCTION_NOTES.md) for the original PE32 x86 (`Odin3 v3.14.1_3B_PatcheD.exe`) 160-function address mapping.
