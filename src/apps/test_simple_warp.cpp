// Simple warp test - based on NVIDIA WarpBlendSample
// Creates a trapezoid warp to verify NVAPI functionality

// Suppress warnings from external headers
#pragma warning(push, 0)
#include <windows.h>
#pragma warning(pop)

#include <iostream>
#include <iomanip>

#pragma warning(push, 0)
#include "external/nvapi/nvapi.h"
#pragma warning(pop)

#pragma comment(lib, "external/nvapi/amd64/nvapi64.lib")

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "Usage: test_simple_warp.exe <displayId>" << std::endl;
        std::cout << "Example: test_simple_warp.exe 0x80061087" << std::endl;
        return 1;
    }

    // Parse display ID
    NvU32 displayId;
    sscanf_s(argv[1], "0x%lx", &displayId);  // Use %lx for NvU32 (unsigned long)

    std::cout << "========================================" << std::endl;
    std::cout << "Simple Warp Test (Trapezoid)" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    std::cout << "Display ID: 0x" << std::hex << displayId << std::dec << std::endl;
    std::cout << std::endl;

    // Initialize NVAPI
    NvAPI_Status status = NvAPI_Initialize();
    if (status != NVAPI_OK) {
        std::cerr << "ERROR: Failed to initialize NVAPI" << std::endl;
        return 1;
    }
    std::cout << "✓ NVAPI initialized" << std::endl;

    // Get display configuration
    NV_SCANOUT_INFORMATION displayInfo;
    memset(&displayInfo, 0, sizeof(displayInfo));
    displayInfo.version = NV_SCANOUT_INFORMATION_VER;

    status = NvAPI_GPU_GetScanoutConfigurationEx(displayId, &displayInfo);
    if (status != NVAPI_OK) {
        std::cerr << "ERROR: Failed to get display configuration" << std::endl;
        NvAPI_Unload();
        return 1;
    }

    // Use simple rectangles for this test
    NvSBox desktopRect = displayInfo.sourceDesktopRect;
    NvSBox sourceViewport = displayInfo.sourceViewportRect;
    NvSBox targetViewport = displayInfo.targetViewportRect;
    NvSBox scanoutRect;
    scanoutRect.sX = 0;
    scanoutRect.sY = 0;
    scanoutRect.sWidth = static_cast<NvS32>(displayInfo.targetDisplayWidth);
    scanoutRect.sHeight = static_cast<NvS32>(displayInfo.targetDisplayHeight);
    NvSBox osRect = desktopRect;  // Use desktop rect as OS rect

    std::cout << "Display configuration:" << std::endl;
    std::cout << "  Source Desktop:   x=" << desktopRect.sX << " y=" << desktopRect.sY 
              << " w=" << desktopRect.sWidth << " h=" << desktopRect.sHeight << std::endl;
    std::cout << "  Source Viewport:  x=" << sourceViewport.sX << " y=" << sourceViewport.sY 
              << " w=" << sourceViewport.sWidth << " h=" << sourceViewport.sHeight << std::endl;
    std::cout << "  Target Viewport:  x=" << targetViewport.sX << " y=" << targetViewport.sY 
              << " w=" << targetViewport.sWidth << " h=" << targetViewport.sHeight << std::endl;
    std::cout << "  Target Display:   w=" << displayInfo.targetDisplayWidth 
              << " h=" << displayInfo.targetDisplayHeight << std::endl;
    std::cout << "  Scanout (calc):   x=" << scanoutRect.sX << " y=" << scanoutRect.sY 
              << " w=" << scanoutRect.sWidth << " h=" << scanoutRect.sHeight << std::endl;
    std::cout << "  OS:               x=" << osRect.sX << " y=" << osRect.sY 
              << " w=" << osRect.sWidth << " h=" << osRect.sHeight << std::endl;
    std::cout << std::endl;

    // Create a simple trapezoid warp
    // This matches the WarpBlendSample logic exactly
    float dstWidth = static_cast<float>(scanoutRect.sWidth) / 2.0f;  // Half width
    float dstHeight = static_cast<float>(scanoutRect.sHeight);
    float dstXShift = dstWidth / 2.0f;  // Quarter width
    float dstLeft = static_cast<float>(scanoutRect.sX) + dstXShift;
    float dstTop = static_cast<float>(scanoutRect.sY);

    float srcLeft = static_cast<float>(desktopRect.sX);
    float srcTop = static_cast<float>(desktopRect.sY);
    float srcWidth = static_cast<float>(desktopRect.sWidth);
    float srcHeight = static_cast<float>(desktopRect.sHeight);

    // Four vertices forming a trapezoid (using TRIANGLESTRIP format)
    float vertices[] = {
        // x, y, u, v, r, q
        dstLeft,                      dstTop,            srcLeft,           srcTop,            0.0f, 1.0f,  // top-left
        dstLeft - dstXShift,          dstTop + dstHeight, srcLeft,           srcTop + srcHeight, 0.0f, 1.0f,  // bottom-left
        dstLeft + dstWidth + dstXShift, dstTop,            srcLeft + srcWidth, srcTop,            0.0f, 1.0f,  // top-right
        dstLeft + dstWidth,           dstTop + dstHeight, srcLeft + srcWidth, srcTop + srcHeight, 0.0f, 1.0f   // bottom-right
    };

    std::cout << "Trapezoid vertices:" << std::endl;
    for (int i = 0; i < 4; i++) {
        std::cout << "  [" << i << "]: "
                  << "x=" << std::setw(8) << vertices[i*6+0] << " "
                  << "y=" << std::setw(8) << vertices[i*6+1] << " "
                  << "u=" << std::setw(8) << vertices[i*6+2] << " "
                  << "v=" << std::setw(8) << vertices[i*6+3] << " "
                  << "r=" << vertices[i*6+4] << " "
                  << "q=" << vertices[i*6+5] << std::endl;
    }
    std::cout << std::endl;

    // Apply warp
    NV_SCANOUT_WARPING_DATA warpingData;
    memset(&warpingData, 0, sizeof(warpingData));
    warpingData.version = NV_SCANOUT_WARPING_VER;
    warpingData.numVertices = 4;
    warpingData.vertexFormat = NV_GPU_WARPING_VERTICE_FORMAT_TRIANGLESTRIP_XYUVRQ;
    warpingData.textureRect = const_cast<NvSBox*>(&osRect);
    warpingData.vertices = vertices;

    int maxNumVertices = 0;
    int sticky = 0;

    std::cout << "Applying trapezoid warp..." << std::endl;
    status = NvAPI_GPU_SetScanoutWarping(displayId, &warpingData, &maxNumVertices, &sticky);
    
    if (status != NVAPI_OK) {
        NvAPI_ShortString errorString;
        NvAPI_GetErrorMessage(status, errorString);
        std::cerr << "ERROR: NvAPI_GPU_SetScanoutWarping failed: " << errorString << std::endl;
        std::cerr << "  Max vertices supported: " << maxNumVertices << std::endl;
        NvAPI_Unload();
        return 1;
    }

    std::cout << "✓ Warp applied successfully" << std::endl;
    std::cout << "  Max vertices supported: " << maxNumVertices << std::endl;
    std::cout << "  Sticky (persists on reboot): " << (sticky ? "Yes" : "No") << std::endl;
    std::cout << std::endl;

    // Verify warp is enabled
    NV_SCANOUT_WARPING_STATE_DATA warpState;
    memset(&warpState, 0, sizeof(warpState));
    warpState.version = NV_SCANOUT_WARPING_STATE_VER;

    status = NvAPI_GPU_GetScanoutWarpingState(displayId, &warpState);
    if (status == NVAPI_OK) {
        std::cout << "Warp state query:" << std::endl;
        std::cout << "  Enabled: " << (warpState.bEnabled ? "YES" : "NO") << std::endl;
        std::cout << std::endl;

        if (!warpState.bEnabled) {
            std::cerr << "WARNING: Warp was set but driver reports it's not enabled!" << std::endl;
            std::cerr << "This usually means the GPU rejected the mesh data." << std::endl;
        }
    }

    std::cout << "========================================" << std::endl;
    std::cout << "Keeping process alive for 10 seconds..." << std::endl;
    std::cout << "You should see a trapezoid distortion." << std::endl;
    std::cout << "Press Ctrl+C to exit early." << std::endl;
    std::cout << "========================================" << std::endl;

    for (int i = 10; i > 0; i--) {
        std::cout << "\r" << i << " seconds remaining...  " << std::flush;
        Sleep(1000);
    }
    std::cout << "\rExiting...                " << std::endl;

    NvAPI_Unload();
    return 0;
}
