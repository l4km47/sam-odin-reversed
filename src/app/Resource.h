#pragma once

// ============================================================================
// Resource IDs extracted from PE resource directory (Dialogs, Bitmaps, Icons,
// Accelerators, and String Tables) of Odin3 v3.14.1_3B_PatcheD.exe
// ============================================================================

// Dialog IDs
#define IDD_ABOUTBOX                    100
#define IDD_ODIN3_DIALOG                102
#define IDD_GUNZIP_DIALOG               141

// Icons, Bitmaps, and Accelerators
#define IDR_MAINFRAME                   128
#define IDB_STATUS_130                  130
#define IDB_STATUS_131                  131
#define IDB_STATUS_132                  132
#define IDB_STATUS_133                  133
#define IDB_STATUS_134                  134
#define IDB_STATUS_135                  135
#define IDB_STATUS_136                  136
#define IDB_STATUS_138                  138
#define IDB_STATUS_139                  139
#define IDR_ACCELERATOR                 140

// About Dialog Controls (IDD_ABOUTBOX)
#define IDC_STATIC_VERSION              1070
#define IDC_EDIT_LICENSE                1087

// Gunzip Dialog Controls (IDD_GUNZIP_DIALOG)
#define IDC_GUNZIP_PROGRESS             1079
#define IDC_GUNZIP_STATUS               1080

// Main Dialog Controls (IDD_ODIN3_DIALOG)
#define IDC_CHK_RE_PARTITION            1018
#define IDC_CHK_AUTO_REBOOT             1019
#define IDC_CHK_F_RESET_TIME            1020
#define IDC_CHK_DEVICE_INFO             1021
#define IDC_EDIT_MODEL                  1023
#define IDC_RICHEDIT_LOG                1027
#define IDC_BTN_START                   1028
#define IDC_BTN_RESET                   1029
#define IDC_BTN_EXIT                    1030
#define IDC_CHK_AP                      1031
#define IDC_CHK_CP                      1032
#define IDC_CHK_CSC                     1033
#define IDC_CHK_BL                      1034
#define IDC_BTN_PIT                     1035
#define IDC_BTN_AP                      1036
#define IDC_BTN_CP                      1037
#define IDC_BTN_CSC                     1038
#define IDC_BTN_BL                      1039
#define IDC_BTN_MASS_DL                 1040
#define IDC_EDIT_PIT                    1041
#define IDC_EDIT_AP                     1042
#define IDC_EDIT_CP                     1043
#define IDC_EDIT_CSC                    1044
#define IDC_EDIT_BL                     1045
#define IDC_CHK_USERDATA                1047
#define IDC_BTN_USERDATA                1048
#define IDC_EDIT_USERDATA               1049
#define IDC_CHK_NAND_ERASE              1051
#define IDC_CHK_FLASH_LOCK              1052
#define IDC_STATIC_PORT_FRAME           1053
#define IDC_STATIC_STATUS_BOX_BASE      1054  // 1054..1061 (8 slots)
#define IDC_STATIC_STATUS_TEXT_BASE     1062  // 1062..1069 (8 slots)
#define IDC_CHK_RTN_FOR_SPRINT          1070
#define IDC_CHK_DECOMPRESS_DATA         1071
#define IDC_EDIT_AUTO_START             1073
#define IDC_CHK_REBOOT_DOWNLOAD         1075
#define IDC_TAB_INFO                    1076
#define IDC_STATIC_AUTO_START           1077
#define IDC_STATIC_HOME_TIPS            1078
#define IDC_PROGRESS_BASE               1100  // 1100..1179 (80 slots)
#define IDC_STATIC_PORT_BASE            1300  // 1300..1379 (80 slots)
#define IDC_STATIC_TIME_BASE            1400  // 1400..1479 (80 dynamic CStatic slots)
#define IDC_STATIC_ID_BASE              1500  // 1500..1579 (80 dynamic CStatic slots)

// String Table IDs (RT_STRING blocks 7 & 8)
#define IDS_ABOUTBOX                    101   // "Odin3 정보(&A)..."
#define IDS_ERR_OPEN_COM                102   // "Can't open the serial(COM) port."
#define IDS_ERR_OPEN_FILE               103   // "Can't open the specified file."
#define IDS_ERR_NO_PIT                  104   // "There is no PIT partition."
#define IDS_ERR_WRITE_FAIL              105   // "Complete(Write) operation failed."
#define IDS_ERR_REPARTITION_FAIL        106   // "Re-Partition operation failed."
#define IDS_ERR_CABLE_DISCONNECT        107   // "Cable disconnected."
#define IDS_ERR_NO_MEMORY               108   // "There is no memory."
#define IDS_ERR_INVALID_MD5             109   // "MD5 hash value is invalid."
#define IDS_ERR_LOCK_FAIL               110   // "Lock operation failed."
#define IDS_CHECK_FOR_UPDATE            111   // "Check for update"
#define IDS_FAIL_DEVICE_INFO            112   // "FAIL! (DeviceInfo)"
#define IDS_FAIL_EXT4                   113   // "FAIL! (Ext4)"
#define IDS_FAIL_SIZE                   114   // "FAIL! (Size)"
#define IDS_FAIL_AUTH                   115   // "FAIL! (Auth)"
#define IDS_FAIL_WRITE                  116   // "FAIL! (Write)"
#define IDS_FAIL_ERASE                  117   // "FAIL! (Erase)"
#define IDS_FAIL_WP                     118   // "FAIL! (WP)"

// MFC / System Command IDs
#ifndef ID_HELP_FINDER
#define ID_HELP_FINDER                  57670 // 0xE146
#endif
