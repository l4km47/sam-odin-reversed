# Reconstructed C++ Source — `Odin3 v3.14.1_3B_PatcheD.exe`

Clean C++17 / MFC reconstruction of the application-specific portion of `Odin3 v3.14.1_3B_PatcheD.exe` (PE32 x86, SHA-256 `6e4707ba3c84e475453b8aa2f73747d6957a13b74c0c4cb7adc7853f26697c77`).

## Excluded Library & Runtime Ranges

- **zlib 1.2.5**: `0x438660 .. 0x43FFF0`
- **Crypto++**: `0x440000 .. 0x46174F` (plus Crypto++/STL template instantiations in `0x404B00 .. 0x409D4F` and `0x40D000 .. 0x41BDFF`)
- **LZ4 1.8.0**: `0x461750 .. 0x46703D`
- **CRT / MFC / ATL / STL**: `>= 0x46703E` (except entry point `WinMain` / `AfxWinMain` at `0x5D93A3`) and compiler/STL glue (`0x429E80 .. 0x42DA20`, `0x436A10 .. 0x437780`)

## Function Address Mapping (160 Functions)

### `Odin3App.cpp` / `Odin3App.h` (9 functions)

| Address | Reconstructed Symbol | Notes |
| :--- | :--- | :--- |
| `0x41D900` | `COdin3App::COdin3App()` | `theApp` dynamic init at `0x401060` |
| `0x41D980` | `COdin3App::~COdin3App()` | Deleting dtor thunk `0x41D930` |
| `0x41D9A0` | `COdin3App::InitInstance()` | Dialog modal startup + `InitCommonControlsEx` / `AfxInitRichEdit2` |
| `0x41DB70` | `COdin3App::UpdateWindowTitleAndName()` | Formats `L"Odin3 v%.2f"` using `3.1401` (`0x637568`) |
| `0x41DC20` | `CAboutDlg::CAboutDlg()` | `IDD = 100` |
| `0x41DCA0` | `CAboutDlg::~CAboutDlg()` | Deleting dtor thunk `0x41DC50` |
| `0x41DCC0` | `CAboutDlg::DoDataExchange(CDataExchange*)` | |
| `0x41DD00` | `CAboutDlg::OnBnClickedOpenSourceLicenses()` | Launches Open Source License dialog/view on `IDCANCEL` |
| `0x5D93A3` | `WinMain(...)` | Optional `ODIN3_EXPLICIT_WINMAIN` forwarding to MFC startup |

### `Gunzip.cpp` / `Gunzip.h` (14 functions)

| Address | Reconstructed Symbol | Notes |
| :--- | :--- | :--- |
| `0x401BE0` | `GunzipEngine::ResetProgress()` | Resets global progress counters |
| `0x401C00` | `GunzipEngine::UpdateProgress(int)` | Posts progress delta to `CGunzipDlg` (`WM_GUNZIP_CONTROL`) |
| `0x401C50` | `GunzipEngine::ReadChunk(GunInputState*, uint8_t**)` | Buffered POSIX `_read` callback (`0x4000`-byte chunks) |
| `0x401CF0` | `GunzipEngine::WriteChunk(GunOutputState*, const uint8_t*, unsigned)` | Buffered `_write` + `crc32` |
| `0x401D90` | `GunzipEngine::UnLzw(unsigned, const uint8_t*, GunInputState*, int, z_stream*)` | Unix compress (`.Z`) LZW decoder |
| `0x402510` | `GunzipEngine::Lunpipe(z_stream*, int, int)` | Adapted from `zlib/examples/gun.c` with cancel check |
| `0x4031F0` | `GunzipEngine::GunzipFile(z_stream*, const char*, const char*, int)` | Entry point for `.gz`/`.Z` decompression |
| `0x403610` | `CGunzipDlg::CGunzipDlg(CWnd*)` | `IDD = 141` (`0x403600` runtime class helper) |
| `0x4036F0` | `CGunzipDlg::~CGunzipDlg()` | Deleting dtor thunk `0x4036A0` |
| `0x403730` | `CGunzipDlg::DoDataExchange(CDataExchange*)` | Binds `m_progressCtrl` (`1097`) |
| `0x4037A0` | `CGunzipDlg::OnInitDialog()` | Starts worker thread `WorkerThreadProc` |
| `0x4038A0` | `CGunzipDlg::WorkerThreadProc(LPVOID)` | Runs `GunzipEngine::GunzipFile` |
| `0x403960` | `CGunzipDlg::OnGunzipControl(WPARAM, LPARAM)` | Handles `WM_APP + 21` step/done UI messages |
| `0x4039F0` | `CGunzipDlg::OnCancel()` | Signals abort flag `g_gunzipCancelRequested` |

### `DownloadEngine.cpp` / `DownloadEngine.h` — `CLz4Frame` (4 functions)

| Address | Reconstructed Symbol | Notes |
| :--- | :--- | :--- |
| `0x404AB0` | `CLz4Frame::CLz4Frame()` | Initializes `Lz4FrameInfo` |
| `0x404AF0` | `CLz4Frame::ParseHeader(CFile&)` | Validates LZ4 magic `0x184D2204`, flags, content size |
| `0x404C30` | `CLz4Frame::DecompressChunk(CFile&, void*, int)` | Decodes LZ4 block sequence via `LZ4_decompress_safe` |
| `0x404D60` | `CLz4Frame::MeasureCompressedChunk(CFile&, int)` | Computes compressed byte span for `chunkUncompressed` |

### `ManifestVerifier.cpp` / `ManifestVerifier.h` (13 functions)

| Address | Reconstructed Symbol | Notes |
| :--- | :--- | :--- |
| `0x409D50` | `CManifestVerifier::CManifestVerifier(const char*)` | Loads embedded RSA-2048 keys |
| `0x409E30` | `CManifestVerifier::~CManifestVerifier()` | |
| `0x409E90` | `CManifestVerifier::CheckOrGetVersion(char*)` | Validates/outputs `VERSION` field |
| `0x409F80` | `CManifestVerifier::CheckOrAppendBlacklist(char*)` | Checks/outputs `BLKLIST` field |
| `0x40A100` | `CManifestVerifier::ParseTarSize(const uint8_t*)` | Octal & GNU base-256 size parser |
| `0x40A1E0` | `CManifestVerifier::IsMetaDataPath(const std::string&)` | Checks `meta-data/` prefix |
| `0x40A280` | `CManifestVerifier::IsManifestEntry(const std::string&)` | Checks `meta-data/*.mf` and extracts key index |
| `0x40A380` | `CManifestVerifier::VerifyTarFile(uint64_t)` | Standalone `.tar` manifest + SHA-256 verification |
| `0x40B570` | `CManifestVerifier::VerifyOckTarStream(int64_t)` | `.ock` embedded TAR manifest verification |
| `0x40BCA0` | `CManifestVerifier::VerifyRsaSignature(const char*, int)` | RSA-2048 PKCS#1 v1.5 SHA-256 check |
| `0x40C760` | `CManifestVerifier::DecryptManifestBody(const char*, int)` | AES-128-CBC decryption |
| `0x40CC90` | `CManifestVerifier::MatchesModelBypassMarker(const uint8_t*, size_t)` | SHA-256 check against `kExpectedModelSha256` |
| `0x40CE40` | `CManifestVerifier::MatchesPartitionBypassMarker(const uint8_t*)` | SHA-256 check against `kExpectedBypassSha256` |

### `MD5.cpp` / `MD5.h` (9 functions)

| Address | Reconstructed Symbol | Notes |
| :--- | :--- | :--- |
| `0x41BE60` | `CMD5::CMD5()` | `= default` |
| `0x41BEB0` | `CMD5::~CMD5()` | Deleting dtor thunk `0x41BE80` |
| `0x41BED0` | `CMD5::ComputeFileMD5(CFile&, char*, size_t, uint64_t)` | Reads file in `0x8000` chunks and returns uppercase hex |
| `0x41C130` | `CMD5::Init(MD5Context*)` | RFC 1321 IV initialization |
| `0x41C1B0` | `CMD5::Update(MD5Context*, const void*, uint32_t)` | |
| `0x41C300` | `CMD5::Final(uint8_t[16], MD5Context*)` | |
| `0x41C3C0` | `CMD5::Transform(uint32_t[4], const uint8_t[64])` | 64-round compression function |
| `0x41D4C0` | `CMD5::Encode(uint8_t*, const uint32_t*, uint32_t)` | |
| `0x41D560` | `CMD5::Decode(uint32_t*, const uint8_t*, uint32_t)` | |

### `Odin3Dlg.cpp` / `Odin3Dlg.h` (48 functions)

| Address | Reconstructed Symbol | Notes |
| :--- | :--- | :--- |
| `0x41DDE0` | `COdin3Dlg::COdin3Dlg(CWnd*)` | Loads `IDR_MAINFRAME` and `IDB_STATUS_130..139` |
| `0x41E0F0` | `COdin3Dlg::~COdin3Dlg()` | Deleting dtor thunk `0x41E0A0` |
| `0x41E240` | `COdin3Dlg::DoDataExchange(CDataExchange*)` | |
| `0x41E3E0` | `COdin3Dlg::OnInitDialog()` | Calls `LoadIniSettings`, `InitializeTabsAndWindowSize`, `ScanRegistryPorts` |
| `0x41E540` | `COdin3Dlg::OnSysCommand(UINT, LPARAM)` | Handles `IDM_ABOUTBOX` |
| `0x41E5D0` | `COdin3Dlg::OnPaint()` | |
| `0x41E6F0` | `COdin3Dlg::OnQueryDragIcon()` | Returns `m_hIcon` |
| `0x41E710` | `COdin3Dlg::PreTranslateMessage(MSG*)` | Suppresses `VK_ESCAPE`, translates `m_hAccel` |
| `0x41E790` | `COdin3Dlg::OnDeviceChange(UINT, DWORD_PTR)` | Handles `DBT_DEVTYP_PORT` |
| `0x41E820` | `COdin3Dlg::OnDestroy()` | Kills timer & destroys `CDeviceManager` |
| `0x41E860` | `COdin3Dlg::OnBnClickedStart()` | Thunk `0x41E840` calls `0x41E860`; packs `OdinDownloadParams` (`0xE7C` bytes) |
| `0x41EC10` | `COdin3Dlg::OnBnClickedReset()` | Resets slot fields & INI defaults |
| `0x41EE20` | `COdin3Dlg::OnBnClickedPit()` | PIT file picker |
| `0x41EF50` | `COdin3Dlg::OnBnClickedAp()` | Delegates to `HandleFileSlotBrowse` |
| `0x41F270` | `COdin3Dlg::OnBnClickedCp()` | Delegates to `HandleFileSlotBrowse` |
| `0x41F590` | `COdin3Dlg::OnBnClickedCsc()` | Delegates to `HandleFileSlotBrowse` |
| `0x41F8B0` | `COdin3Dlg::OnBnClickedBl()` | Delegates to `HandleFileSlotBrowse` |
| `0x41FBE0` | `COdin3Dlg::OnBnClickedUserdata()` | Delegates to `HandleFileSlotBrowse` |
| `0x41FF00` | `COdin3Dlg::OnBnClickedMassDl()` | Triggers `RebootAllToOdin` |
| `0x420020` | `COdin3Dlg::OnOdinPortStart(WPARAM, LPARAM)` | `WM_ODIN_PORT_START` |
| `0x420090` | `COdin3Dlg::OnOdinPortComplete(WPARAM, LPARAM)` | `WM_ODIN_PORT_COMPLETE` |
| `0x4203D0` | `COdin3Dlg::PumpMessagesForMs(DWORD)` | Message pump helper |
| `0x420430` | `COdin3Dlg::OnOdinPortProgress(WPARAM, LPARAM)` | `WM_ODIN_PORT_PROGRESS` |
| `0x420520` | `COdin3Dlg::OnOdinPortError(WPARAM, LPARAM)` | `WM_ODIN_PORT_ERROR` |
| `0x420670` | `COdin3Dlg::OnOdinLogMessage(WPARAM, LPARAM)` | `WM_ODIN_LOG_MESSAGE` |
| `0x420840` | `COdin3Dlg::OnOdinPortEvent(WPARAM, LPARAM)` | `WM_ODIN_PORT_EVENT` |
| `0x4209C0` | `COdin3Dlg::CreateMassDownloadLabels()` | Creates dynamic port controls for slots `0..79` |
| `0x424A00` | `COdin3Dlg::CollectControlPointers()` | Populates UI pointer arrays for slots `0..79` |
| `0x424B40` | `COdin3Dlg::LayoutInitialPortSlots()` | Positions initial 8 COM port slots |
| `0x424C70` | `COdin3Dlg::InitializeControlFonts()` | Configures bold fonts (`Tahoma`) |
| `0x424E00` | `COdin3Dlg::LoadIniSettings()` | Reads `.\Odin3.ini` and verifies title string `L"Odin3. [Android + SLP]"` |
| `0x425A80` | `COdin3Dlg::InitializeTabsAndWindowSize()` | Initializes Log / Option / Pit / MassDL tabs |
| `0x425B60` | `COdin3Dlg::ResetPortSlotIndicators()` | Clears slot progress & colors |
| `0x425C60` | `COdin3Dlg::SetControlsBusy(bool)` | Enables/disables UI buttons during transfer |
| `0x425DE0` | `COdin3Dlg::VerifyTarMd5File(const wchar_t*)` | Verifies `.tar.md5` trailer hash |
| `0x426280` | `COdin3Dlg::OnCtlColor(CDC*, CWnd*, UINT)` | Slot background coloring |
| `0x426330` | `COdin3Dlg::OnBnClickedExit()` | Posts close |
| `0x426350` | `COdin3Dlg::OnSize(UINT, int, int)` | |
| `0x426380` | `COdin3Dlg::DecompressGzipInputs(OdinDownloadParams*)` | Invokes `CGunzipDlg` for `.gz` firmware slots |
| `0x426880` | `COdin3Dlg::OnNmCustomDrawProgress2(NMHDR*, LRESULT*)` | |
| `0x4268A0` | `COdin3Dlg::ApplySlotButtonPermissions()` | Enforces `ButtonOption` INI flags |
| `0x4269E0` | `COdin3Dlg::ValidateDroppedOrSelectedMd5(const wchar_t*)` | Wrapper around `VerifyTarMd5File` with log output |
| `0x426CC0` | `COdin3Dlg::OnOdinAutoStart(WPARAM, LPARAM)` | `WM_ODIN_AUTOSTART` |
| `0x426D10` | `COdin3Dlg::OnDropFiles(HDROP)` | Assigns dropped `.tar`/`.md5`/`.pit` files to slots |
| `0x427310` | `COdin3Dlg::OnTcnSelChangeTabInfo(NMHDR*, LRESULT*)` | Switches active tab pane |
| `0x427710` | `COdin3Dlg::OnBnClickedRebootDownload()` | `IDC_CHK_REBOOT_DOWNLOAD` handler |
| `0x427740` | `COdin3Dlg::OnNmClickDonateLink(NMHDR*, LRESULT*)` | `IDC_SYSLINK_DONATE` handler |
| `0x427EA0` | `COdin3Dlg::OnTimer(UINT_PTR)` | Updates elapsed download timer |

### `DeviceManager.cpp` / `DeviceManager.h` (16 functions)

| Address | Reconstructed Symbol | Notes |
| :--- | :--- | :--- |
| `0x428B30` | `CDeviceManager::CDeviceManager()` | |
| `0x428C90` | `CDeviceManager::~CDeviceManager()` | Deleting dtor thunk `0x428DE0` |
| `0x428D00` | `CDeviceManager::GetInstance()` | Singleton accessor (`g_pDeviceManager` at `0x6BD3D8`) |
| `0x428DA0` | `CDeviceManager::DestroyInstance()` | |
| `0x428E20` | `CDeviceManager::HandleDeviceChange(int, const wchar_t*, int)` | Assigns/removes COM slots & posts `WM_ODIN_PORT_EVENT` |
| `0x429150` | `CDeviceManager::StartAllDownloads(const OdinDownloadParams*)` | Creates & resumes suspended `DownloadThreadProc` workers |
| `0x4293D0` | `CDeviceManager::RebootAllToOdin()` | Spawns `RebootOdinThreadProc` workers |
| `0x4294B0` | `CDeviceManager::CollectThreadResults(int*, int)` | Joins `m_workerThreads` and tallies exit codes |
| `0x4295D0` | `CDeviceManager::GetSlotForPort(int)` | Looks up UI slot by COM number |
| `0x429610` | `CDeviceManager::GetOrSetSlotTotalBytes(int, uint64_t)` | Gets/updates per-slot total bytes |
| `0x429660` | `CDeviceManager::ScanRegistryPorts(int16_t)` | Scans `HKLM\HARDWARE\DEVICEMAP\SERIALCOMM` |
| `0x429C20` | `CDeviceManager::GetActivePortCount()` | |
| `0x429CA0` | `CDeviceManager::IsSamsungModemPort(const wchar_t*)` | Filters `\Device\ssudmdm*` / `SAMSUNG Mobile USB Modem*` |
| `0x437790` | `CDeviceManager::DownloadThreadProc(LPVOID)` | Worker entry running `CDownloadEngine::RunSequence` |
| `0x437800` | `CDeviceManager::RebootOdinThreadProc(LPVOID)` | Worker entry running `CDownloadEngine::SendRebootOdin` |
| `0x4378F0` | `CDeviceManager::WaitAllThreadsProc(LPVOID)` | Waits for all active threads & broadcasts `g_wmOdinBroadcast` |

### `DownloadEngine.cpp` / `DownloadEngine.h` — `CDownloadEngine` (34 functions)

| Address | Reconstructed Symbol | Notes |
| :--- | :--- | :--- |
| `0x426210` | `CDownloadEngine::SendUiNotification(...)` | Formats `WM_ODIN_*` message to main window |
| `0x42DB30` | `CDownloadEngine::LogOrNotify(...)` | Variadic wrapper forwarding to `SendUiNotification` |
| `0x42DBE0` | `CDownloadEngine::CDownloadEngine(HWND, int)` | Detects One-Click `.ock` trailer (`1544` bytes) if appended |
| `0x42E250` | `CDownloadEngine::~CDownloadEngine()` | |
| `0x42E3C0` | `CDownloadEngine::SetDownloadParams(const OdinDownloadParams*)` | Forces safe flags when `m_bOneClickMode == 1` |
| `0x42E470` | `CDownloadEngine::RunSequence()` | Runs protocol state machine (Steps 0..7) |
| `0x42E5B0` | `CDownloadEngine::ParseOckStream(const wchar_t*, int)` | Parses raw embedded `.ock` stream |
| `0x42EF40` | `CDownloadEngine::ParseTarFile(const wchar_t*, int)` | Parses `.tar` headers & `.lz4` subheaders (`VerifyFileMd5` factored out) |
| `0x430460` | `CDownloadEngine::ParseTarMd5File(const wchar_t*, int)` | Verifies trailing MD5 before `ParseTarFile` |
| `0x4324D0` | `CDownloadEngine::SendCommand(...)` | Sends 1024-byte `OdinCommandPacket` and awaits 8-byte ack |
| `0x4326C0` | `CDownloadEngine::TransmitPacketWithAck(const void*, DWORD)` | Low-level bulk packet write + 8-byte ack |
| `0x4327A0` | `CDownloadEngine::StreamRawPartition(CFile&, uint32_t, const wchar_t*)` | Streams uncompressed partition data |
| `0x4328C0` | `CDownloadEngine::StreamLz4Partition(CLz4Frame*, CFile&, uint32_t, const wchar_t*)` | Streams LZ4-decompressed partition chunks |
| `0x4329E0` | `CDownloadEngine::BindPitEntryToSlot(...)` | Matches `flashFilename` / `fotaFilename` against PIT |
| `0x432B70` | `CDownloadEngine::CopyPitRawToItem(const PitRawEntry*, OdinPartitionItem*)` | |
| `0x432C10` | `CDownloadEngine::ParsePitMapping(const uint8_t*)` | Validates PIT magic `0x12349876` and binds partitions |
| `0x432EE0` | `CDownloadEngine::ValidateDeviceInfo(const uint32_t*)` | Validates `RQT_DEVINFO` (`0x12345678`) against manifest version/blacklist |
| `0x433380` | `CDownloadEngine::SendCompressedPartition(CFile&, OdinPartitionItem*)` | Streams raw `.lz4` frame (`RQT_XMIT` subcommands 5/6/7) |
| `0x433880` | `CDownloadEngine::SendSlotPartitions(CFile&, std::vector<OdinPartitionItem*>&)` | Flashes all items in a firmware slot |
| `0x433E90` | `CDownloadEngine::ReportXmitFailure(int32_t)` | Maps negative device ack codes to resource error strings |
| `0x434170` | `CDownloadEngine::AnalyzeFiles()` | Step 0: dispatches `.ock`, `.tar`, `.tar.md5`, manifest checks |
| `0x434D50` | `CDownloadEngine::StepSetupConnection()` | Step 1: sends `ODIN` and expects `LOKE` |
| `0x434FB0` | `CDownloadEngine::StepInitializeSession()` | Step 2: `RQT_SESSION` handshake, version, total bytes, packet size |
| `0x435240` | `CDownloadEngine::StepSetPit()` | Step 4: uploads `.pit` when `bRePartition` or embedded PIT is set |
| `0x435750` | `CDownloadEngine::StepGetPitForMapping()` | Step 5: reads device PIT & sends erase-all if enabled |
| `0x435AD0` | `CDownloadEngine::StepVerifyDeviceInfo()` | Step 3: `RQT_DEVINFO` check |
| `0x435DE0` | `CDownloadEngine::StepFlashPartitions()` | Step 6: executes `SendSlotPartitions` for active slots |
| `0x436180` | `CDownloadEngine::StepCloseAndReboot()` | Step 7: `RQT_CLOSE` (session close + reboot) |
| `0x436380` | `CDownloadEngine::ComputeChunkSize(const OdinPartitionItem*)` | Determines transfer packet chunk size per `deviceType` |
| `0x436440` | `CDownloadEngine::ParseTarOctal32(const char*, uint32_t*)` | |
| `0x4364B0` | `CDownloadEngine::ParseTarSize64(const uint8_t*, uint64_t*)` | |
| `0x4365B0` | `CDownloadEngine::VerifyTarManifest(int)` | Runs `CManifestVerifier` on `.tar` / `.tar.md5` |
| `0x436750` | `CDownloadEngine::VerifyOckManifest(int)` | Runs `CManifestVerifier` on `.ock` stream |
| `0x436970` | `CDownloadEngine::SendRebootOdin(int)` | Sends `REBOOT_ODIN` over serial |

### `SerialPort.cpp` / `SerialPort.h` (13 functions)

| Address | Reconstructed Symbol | Notes |
| :--- | :--- | :--- |
| `0x4379D0` | `CWinRs232cSync::OpenPort(int)` | Opens `\\.\COM<N>` (falling back to `COM<N>`) |
| `0x437A80` | `CWinRs232cSync::ClosePort()` | |
| `0x437AB0` | `CWinRs232cSync::Write(const void*, DWORD, DWORD*, bool)` | Overlapped bulk write |
| `0x437B00` | `CWinRs232cSync::Read(void*, DWORD, DWORD*, bool)` | Loops `ReadOverlapped` until requested byte count |
| `0x437CE0` | `CWinRs232cSync::CWinRs232cSync()` | Allocates 5000-byte work buffer, initializes `OVERLAPPED` |
| `0x437D50` | `CWinRs232cSync::~CWinRs232cSync()` | Deleting dtor thunk `0x437D20` |
| `0x437DB0` | `CWinRs232cSync::InitEvents(int, int, int)` | Allocates manual-reset events & scratch buffer |
| `0x437EF0` | `CWinRs232cSync::OpenFromConfigString(const CStringW&)` | Parses `<port>,<baud>,<parity>,<bits>,<stop>` |
| `0x437FB0` | `CWinRs232cSync::OpenDevice(const CStringW&, DWORD, BYTE, BYTE, BYTE)` | Configures `DCB` and `COMMTIMEOUTS` |
| `0x438190` | `CWinRs232cSync::CloseHandles()` | Frees buffers and closes `HANDLE`s |
| `0x4382D0` | `CWinRs232cSync::IsOpen() const` | |
| `0x438300` | `CWinRs232cSync::WriteOverlapped(const void*, DWORD)` | `WriteFile` + `WAIT_OBJECT_0` wait (60 s timeout) |
| `0x4383F0` | `CWinRs232cSync::ReadOverlapped(void*, DWORD)` | `ReadFile` + `WAIT_OBJECT_0` wait (60 s timeout) |

## Assumptions & Unresolved Items

1. **Extracted Win32 Resources (`Odin3.rc` + `res/`):** Dialogs (`IDD_ABOUTBOX`, `IDD_ODIN3_DIALOG`, `IDD_GUNZIP_DIALOG`), icons (`res/Odin3.ico`), status bitmaps (`res/bitmap_130..139.bmp`), accelerators, manifest (`res/Odin3.manifest`), and strings (`101..118`) were extracted directly from the PE resource directory into [Odin3.rc](file:///d:/repos/sam-odin/reconstructed_src/Odin3.rc). `CMakeLists.txt` configures MSVC/MFC (`x86-windows-static`) and links `ZLIB::ZLIB`, `lz4::lz4`, and `cryptopp::cryptopp`.
3. **Unreferenced Padding / Legacy Class Fields:** Padding arrays in `Structures.h` (`OdinDownloadParams::pad_0xC6C`), `CWinRs232cSync` (`m_pad04`, `m_pad5C`), `CDeviceManager` (`m_reserved000`), and `CDownloadEngine` reflect binary offsets preserved for struct layout parity where fields were unused in observed paths.
4. **Thin Compiler/Library Thunks Omitted as Standalone Entries:**
   - `0x401060` (`theApp` dynamic initializer / `atexit` registration)
   - `0x4031E0` (empty no-op stub inside `GunzipEngine`)
   - `0x403580`, `0x403590`, `0x4035C0` (CRT locale/error formatting helpers used by `gun.c`)
   - `0x403600`, `0x403780`, `0x403790`, `0x403A90`, `0x403AB0`, `0x403B10` (thin MFC `RUNTIME_CLASS` / message-map / `CDialog` wrappers on `CGunzipDlg`)
   - `0x41D8E0`, `0x41D8F0`, `0x41DCE0`, `0x41DCF0` (thin MFC message-map / runtime-class getters on `COdin3App` and `CAboutDlg`)
   - `0x41E3C0`, `0x41E3D0`, `0x41E840` (thin `COdin3Dlg` message-map / command thunk)
   - `0x42DAB0`, `0x42DAD0` (`std::exception` / `std::vector` allocator/helper glue near `CDownloadEngine`)
