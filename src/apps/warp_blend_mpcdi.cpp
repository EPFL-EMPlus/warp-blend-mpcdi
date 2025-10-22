///////////////////////////////////////////////////////////////////////////////
// main.cpp
// 
// Main application for MPCDI warp & blend control
// Command-line interface for applying/removing warp and blend calibration
///////////////////////////////////////////////////////////////////////////////

// TinyEXR implementation (used by MPCDIParser)
#define TINYEXR_USE_MINIZ 0
#define TINYEXR_USE_NANOZLIB 1
#define TINYEXR_IMPLEMENTATION

// Suppress warnings from external library
#pragma warning(push, 0)
#include "tinyexr.h"
#pragma warning(pop)

#include "MPCDIParser.h"
#include "MPCDIData.h"
#include "NVAPIWrapper.h"
#include "WarpBlendController.h"
#include "EXRLoader.h"
#include <iostream>
#include <iomanip>
#include <string>
#include <limits>
#include <Windows.h>

///////////////////////////////////////////////////////////////////////////////
// Version Information
///////////////////////////////////////////////////////////////////////////////

const char* VERSION = "1.0.0";
const char* APP_NAME = "MPCDI Warp & Blend Controller";

///////////////////////////////////////////////////////////////////////////////
// Helper Functions
///////////////////////////////////////////////////////////////////////////////

void printSeparator() {
    std::cout << "========================================" << std::endl;
}

void printVersion() {
    std::cout << APP_NAME << " v" << VERSION << std::endl;
}

void printUsage(const char* programName) {
    printSeparator();
    printVersion();
    printSeparator();
    std::cout << std::endl;
    std::cout << "Usage:" << std::endl;
    std::cout << "  " << programName << " enable <exr> <screen_id> [--blend] [--export-obj]" << std::endl;
    std::cout << "  " << programName << " disable" << std::endl;
    std::cout << "  " << programName << " status" << std::endl;
    std::cout << std::endl;
    std::cout << "Commands:" << std::endl;
    std::cout << "  enable     - Apply warp from EXR file to specified screen" << std::endl;
    std::cout << "  disable    - Remove warp from all screens" << std::endl;
    std::cout << "  status     - Show current warp status" << std::endl;
    std::cout << std::endl;
    std::cout << "Arguments:" << std::endl;
    std::cout << "  <exr>        - Path to EXR warp mesh file (R=U, G=V, B=Blend)" << std::endl;
    std::cout << "  <screen_id>  - Display ID in decimal or hex (e.g., 2181435527 or 0x82061087)" << std::endl;
    std::cout << std::endl;
    std::cout << "Options:" << std::endl;
    std::cout << "  --blend      - Enable alpha blending using blue channel from EXR" << std::endl;
    std::cout << "  --export-obj - Export debug OBJ files for mesh visualization" << std::endl;
    std::cout << std::endl;
    std::cout << "Examples:" << std::endl;
    std::cout << "  " << programName << " enable warp.exr 0x82061087" << std::endl;
    std::cout << "  " << programName << " enable warp.exr 0x82061087 --blend" << std::endl;
    std::cout << "  " << programName << " enable warp.exr 2181435527 --blend --export-obj" << std::endl;
    std::cout << "  " << programName << " disable" << std::endl;
    std::cout << "  " << programName << " status" << std::endl;
    std::cout << std::endl;
    std::cout << "Notes:" << std::endl;
    std::cout << "  - Requires NVIDIA Quadro or RTX Professional GPU" << std::endl;
    std::cout << "  - Use 'status' to find your screen_id" << std::endl;
    std::cout << "  - EXR Format: R=U coord, G=V coord, B=Blend alpha (0-1)" << std::endl;
    std::cout << std::endl;
}

bool parseDisplayId(const std::string& str, NvU32& displayId) {
    try {
        if (str.find("0x") == 0 || str.find("0X") == 0) {
            displayId = std::stoul(str, nullptr, 16);
        } else {
            displayId = std::stoul(str, nullptr, 10);
        }
        return true;
    } catch (...) {
        return false;
    }
}

void printDisplayInfo(const DisplayInfo& display, int index) {
    std::cout << "Display " << index << ":" << std::endl;
    std::cout << "  ID:          0x" << std::hex << std::setw(8) << std::setfill('0') 
              << display.displayId << std::dec << std::setfill(' ') << std::endl;
    std::cout << "  Resolution:  " << display.scanoutRect.sWidth << "x" 
              << display.scanoutRect.sHeight << std::endl;
    std::cout << "  Warp:        " << (display.hasWarp ? "ENABLED" : "DISABLED") << std::endl;
    std::cout << "  Blend:       " << (display.hasBlend ? "ENABLED" : "DISABLED") << std::endl;
}

///////////////////////////////////////////////////////////////////////////////
// Command Implementations
///////////////////////////////////////////////////////////////////////////////

int cmdVersion() {
    printSeparator();
    printVersion();
    printSeparator();
    std::cout << std::endl;
    std::cout << "Copyright (c) 2025" << std::endl;
    std::cout << "Build Date: " << __DATE__ << " " << __TIME__ << std::endl;
    std::cout << std::endl;
    return 0;
}

int cmdDisplays() {
    printSeparator();
    std::cout << "AVAILABLE DISPLAYS" << std::endl;
    printSeparator();
    std::cout << std::endl;
    
    NVAPIWrapper nvapi;
    
    if (!nvapi.initialize()) {
        std::cerr << "ERROR: Failed to initialize NVAPI" << std::endl;
        std::cerr << "  " << nvapi.getError() << std::endl;
        return 1;
    }
    
    if (nvapi.enumerateGPUs() == 0) {
        std::cerr << "ERROR: No NVIDIA GPUs found" << std::endl;
        return 1;
    }
    
    int displayCount = nvapi.enumerateDisplays();
    if (displayCount == 0) {
        std::cerr << "ERROR: No active displays found" << std::endl;
        return 1;
    }
    
    // Check GPU compatibility
    const std::vector<DisplayInfo>& displays = nvapi.getDisplays();
    if (!displays.empty() && displays[0].gpuHandle) {
        NvAPI_ShortString gpuName;
        if (NvAPI_GPU_GetFullName(displays[0].gpuHandle, gpuName) == NVAPI_OK) {
            std::cout << "GPU: " << gpuName << std::endl;
            std::string gpuNameStr(gpuName);
            if (gpuNameStr.find("GeForce") != std::string::npos) {
                std::cout << "WARNING: GeForce GPUs do NOT support warp & blend!" << std::endl;
                std::cout << "         Use NVIDIA Quadro or RTX Professional series." << std::endl;
            }
            std::cout << std::endl;
        }
    }
    
    // List displays
    for (int i = 0; i < displayCount; i++) {
        const DisplayInfo* display = nvapi.getDisplay(i);
        if (display) {
            printDisplayInfo(*display, i);
            std::cout << std::endl;
        }
    }
    
    std::cout << "Total displays: " << displayCount << std::endl;
    
    return 0;
}

int cmdStatus() {
    printSeparator();
    std::cout << "WARP & BLEND STATUS" << std::endl;
    printSeparator();
    std::cout << std::endl;
    
    WarpBlendController controller;
    
    if (!controller.initialize()) {
        std::cerr << "ERROR: Failed to initialize controller" << std::endl;
        std::cerr << "  " << controller.getError() << std::endl;
        return 1;
    }
    
    // Get current status
    bool isEnabled = controller.isEnabled();
    std::cout << "Status:      " << (isEnabled ? "ENABLED" : "DISABLED") << std::endl;
    
    std::cout << std::endl;
    
    // Show display information
    std::cout << "Display Information:" << std::endl;
    const NVAPIWrapper* nvapi = controller.getNVAPI();
    if (nvapi) {
        const std::vector<DisplayInfo>& displays = nvapi->getDisplays();
        for (size_t i = 0; i < displays.size(); i++) {
            printDisplayInfo(displays[i], static_cast<int>(i));
        }
    }
    
    return 0;
}

int cmdEnable(const std::string& exrPath, const char* displayIdStr, bool useBlend = false, bool exportObj = false) {
    printSeparator();
    if (useBlend) {
        std::cout << "ENABLING WARP & BLEND" << std::endl;
    } else {
        std::cout << "ENABLING WARP" << std::endl;
    }
    printSeparator();
    std::cout << std::endl;
    
    // Parse display ID (required)
    NvU32 displayId = 0;
    if (!displayIdStr) {
        std::cerr << "ERROR: screen_id is required" << std::endl;
        std::cerr << "Use 'status' command to find your screen_id" << std::endl;
        return 1;
    }
    
    if (!parseDisplayId(std::string(displayIdStr), displayId)) {
        std::cerr << "ERROR: Invalid screen_id format: " << displayIdStr << std::endl;
        std::cerr << "Expected decimal (e.g., 2181435527) or hex (e.g., 0x82061087)" << std::endl;
        return 1;
    }
    
    std::cout << "Target screen: 0x" << std::hex << displayId << std::dec << std::endl;
    if (useBlend) {
        std::cout << "Blend mode: ENABLED (using blue channel from EXR)" << std::endl;
    }
    std::cout << std::endl;
    
    WarpBlendController controller;
    
    std::cout << "Step 1: Initializing controller..." << std::endl;
    if (!controller.initialize()) {
        std::cerr << "ERROR: " << controller.getError() << std::endl;
        return 1;
    }
    std::cout << "✓ Controller initialized" << std::endl;
    std::cout << std::endl;
    
    std::cout << "Step 2: Loading EXR warp mesh..." << std::endl;
    std::cout << "  File: " << exrPath << std::endl;
    if (useBlend) {
        std::cout << "  (Blue channel will be used as blend alpha)" << std::endl;
    }
    
    if (!controller.loadWarpBlendFiles(exrPath, "", useBlend)) {
        std::cerr << "ERROR: " << controller.getError() << std::endl;
        return 1;
    }
    std::cout << "✓ EXR loaded successfully" << std::endl;
    std::cout << std::endl;
    
    std::cout << "Step 3: Applying " << (useBlend ? "warp & blend" : "warp") << "..." << std::endl;
    
    // Enable OBJ export if requested (for debugging)
    if (exportObj) {
        controller.getNVAPI()->setExportOBJ(true);
        std::cout << "  OBJ export enabled (debug mode)" << std::endl;
    }
    
    // Apply to specific display
    const MPCDIData* data = controller.getData();
    if (!data) {
        std::cerr << "ERROR: No data loaded" << std::endl;
        return 1;
    }
    
    const MPCDIRegion& region = data->getPrimaryRegion();
    if (!controller.getNVAPI()->applyWarpAndBlend(displayId, region)) {
        std::cerr << "ERROR: " << controller.getNVAPI()->getError() << std::endl;
        return 1;
    }
    std::cout << "✓ Warp & blend applied" << std::endl;
    std::cout << std::endl;
    
    printSeparator();
    std::cout << "SUCCESS" << std::endl;
    printSeparator();
    std::cout << "Keeping process alive (required for warp to stay active)..." << std::endl;
    std::cout << "Press Ctrl+C to exit." << std::endl;
    std::cout << std::endl;
    
    // Keep process alive indefinitely - warp requires this
    while (true) {
        Sleep(1000);
    }
    
    return 0;
}

int cmdEnableEXR(const std::string& exrPath, const char* displayIdStr, bool exportObj = false) {
    printSeparator();
    std::cout << "ENABLING WARP & BLEND FROM EXR" << std::endl;
    printSeparator();
    std::cout << std::endl;
    
    // Parse display ID if provided
    NvU32 displayId = 0;
    if (displayIdStr) {
        if (!parseDisplayId(displayIdStr, displayId)) {
            std::cerr << "ERROR: Invalid display ID: " << displayIdStr << std::endl;
            return 1;
        }
        std::cout << "Target display: 0x" << std::hex << displayId << std::dec << std::endl;
        std::cout << std::endl;
    }
    
    std::cout << "Step 1: Initializing NVAPI..." << std::endl;
    NVAPIWrapper nvapi;
    if (!nvapi.initialize()) {
        std::cerr << "ERROR: " << nvapi.getError() << std::endl;
        return 1;
    }
    
    nvapi.enumerateGPUs();
    nvapi.enumerateDisplays();
    std::cout << "✓ NVAPI initialized" << std::endl;
    std::cout << std::endl;
    
    // If no display ID specified, use primary
    if (displayId == 0) {
        std::cout << "No display ID provided, using primary display..." << std::endl;
        const std::vector<DisplayInfo>& displays = nvapi.getDisplays();
        if (displays.empty()) {
            std::cerr << "ERROR: No displays found" << std::endl;
            return 1;
        }
        displayId = displays[0].displayId;
        std::cout << "Primary display: 0x" << std::hex << displayId << std::dec << std::endl;
        std::cout << std::endl;
    }
    
    std::cout << "Step 2: Loading EXR file..." << std::endl;
    std::cout << "  EXR: " << exrPath << std::endl;
    
    EXRLoader::WarpBlendData exrData;
    try {
        exrData = EXRLoader::loadEXR(exrPath);
        std::cout << "✓ EXR loaded: " << exrData.width << "x" << exrData.height << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << std::endl;
        return 1;
    }
    std::cout << std::endl;
    
    std::cout << "Step 3: Applying warp from UV data..." << std::endl;
    
    // Extract UV and alpha from interleaved data
    // Treat as NaN when: blue channel == 0 OR (red == 0 AND green == 0)
    std::vector<float> uvData;
    std::vector<float> alphaData;
    uvData.reserve(static_cast<size_t>(exrData.width) * static_cast<size_t>(exrData.height) * 2);
    alphaData.reserve(static_cast<size_t>(exrData.width) * static_cast<size_t>(exrData.height));
    
    int nanCount = 0;
    for (size_t i = 0; i < exrData.data.size(); i += 3) {
        float r = exrData.data[i];      // U channel
        float g = exrData.data[i + 1];  // V channel
        float b = exrData.data[i + 2];  // Alpha channel
        
        // Check if pixel should be treated as NaN
        bool isNaN = (b == 0.0f) || (r == 0.0f && g == 0.0f);
        
        if (isNaN) {
            uvData.push_back(std::numeric_limits<float>::quiet_NaN());
            uvData.push_back(std::numeric_limits<float>::quiet_NaN());
            alphaData.push_back(0.0f);
            nanCount++;
        } else {
            uvData.push_back(r);  // U
            uvData.push_back(g);  // V
            alphaData.push_back(b); // Alpha
        }
    }
    
    if (nanCount > 0) {
        float nanPercent = (static_cast<float>(nanCount) * 100.0f) / static_cast<float>(exrData.width * exrData.height);
        std::cout << "  NaN pixels detected: " << nanCount << " (" 
                  << std::fixed << std::setprecision(1) << nanPercent << "%)" << std::endl;
    }
    
    // Enable OBJ export if requested
    nvapi.setExportOBJ(exportObj);
    
    if (!nvapi.applyWarpFromUV(displayId, exrData.width, exrData.height,
                               uvData.data(), alphaData.data())) {
        std::cerr << "ERROR: " << nvapi.getError() << std::endl;
        return 1;
    }
    std::cout << std::endl;
    
    printSeparator();
    std::cout << "SUCCESS" << std::endl;
    printSeparator();
    std::cout << "Keeping process alive (required for warp to stay active)..." << std::endl;
    std::cout << "Press Ctrl+C to exit." << std::endl;
    std::cout << std::endl;
    
    // Keep process alive indefinitely - warp requires this
    while (true) {
        Sleep(1000);
    }
    
    return 0;
}

int cmdDisable(const char* displayIdStr) {
    printSeparator();
    std::cout << "DISABLING WARP & BLEND" << std::endl;
    printSeparator();
    std::cout << std::endl;
    
    // Parse display ID
    NvU32 displayId = 0;
    if (displayIdStr) {
        sscanf_s(displayIdStr, "0x%x", &displayId);
        std::cout << "Target display: 0x" << std::hex << displayId << std::dec << std::endl;
    }
    std::cout << std::endl;
    
    WarpBlendController controller;
    
    if (!controller.initialize()) {
        std::cerr << "ERROR: " << controller.getError() << std::endl;
        return 1;
    }
    
    std::cout << "Removing warp & blend..." << std::endl;
    
    // If no display ID provided, use primary
    if (displayId == 0) {
        if (!controller.disable()) {
            std::cerr << "ERROR: " << controller.getError() << std::endl;
            return 1;
        }
    } else {
        std::cout << "Target: Display 0x" << std::hex << displayId << std::dec << std::endl;
        if (!controller.disableDisplay(displayId)) {
            std::cerr << "ERROR: " << controller.getError() << std::endl;
            return 1;
        }
    }
    
    std::cout << "✓ Warp & blend disabled" << std::endl;
    std::cout << std::endl;
    
    printSeparator();
    std::cout << "SUCCESS" << std::endl;
    printSeparator();
    std::cout << "Warp and blend have been removed from the display." << std::endl;
    std::cout << std::endl;
    std::cout << "NOTE: Keeping process alive to maintain warp data in memory." << std::endl;
    std::cout << "Press Ctrl+C to exit (warp should persist after exit)." << std::endl;
    std::cout << std::endl;
    
    // Keep process alive for 10 seconds to ensure driver has copied the data
    for (int i = 10; i > 0; i--) {
        std::cout << "\rWaiting " << i << " seconds...  " << std::flush;
        Sleep(1000);
    }
    std::cout << "\rWarp data committed. Exiting...             " << std::endl;
    
    return 0;
}

///////////////////////////////////////////////////////////////////////////////
// Main Entry Point
///////////////////////////////////////////////////////////////////////////////

int main(int argc, char* argv[]) {
    // Enable UTF-8 console output for checkmarks/symbols
    SetConsoleOutputCP(CP_UTF8);
    
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }
    
    std::string command = argv[1];
    
    // Version command
    if (command == "version" || command == "--version" || command == "-v") {
        return cmdVersion();
    }
    
    // Help command
    if (command == "help" || command == "--help" || command == "-h" || command == "?") {
        printUsage(argv[0]);
        return 0;
    }
    
    // Enable command
    if (command == "enable") {
        if (argc < 4) {
            std::cerr << "ERROR: 'enable' requires <exr> <screen_id>" << std::endl;
            std::cerr << "  <exr>        - EXR warp mesh file" << std::endl;
            std::cerr << "  <screen_id>  - Display ID (use 'status' to find)" << std::endl;
            std::cout << std::endl;
            printUsage(argv[0]);
            return 1;
        }
        
        // Parse optional flags
        bool useBlend = false;
        bool exportObj = false;
        for (int i = 4; i < argc; i++) {
            std::string arg = argv[i];
            if (arg == "--blend") {
                useBlend = true;
            } else if (arg == "--export-obj") {
                exportObj = true;
            } else {
                std::cerr << "ERROR: Unknown option: " << arg << std::endl;
                std::cout << std::endl;
                printUsage(argv[0]);
                return 1;
            }
        }
        
        return cmdEnable(argv[2], argv[3], useBlend, exportObj);
    }
    
    // Disable command
    if (command == "disable" || command == "remove" || command == "clear") {
        const char* displayIdStr = (argc >= 3) ? argv[2] : nullptr;
        return cmdDisable(displayIdStr);
    }
    
    // Status command
    if (command == "status") {
        return cmdStatus();
    }
    
    // Unknown command
    std::cerr << "ERROR: Unknown command: " << command << std::endl;
    std::cerr << "Valid commands: enable, disable, status" << std::endl;
    std::cout << std::endl;
    printUsage(argv[0]);
    return 1;
}
