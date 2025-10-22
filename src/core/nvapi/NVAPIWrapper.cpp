///////////////////////////////////////////////////////////////////////////////
// NVAPIWrapper.cpp
// 
// Implementation of NVAPI wrapper for warp and blend functionality
///////////////////////////////////////////////////////////////////////////////

#include "NVAPIWrapper.h"

// Suppress warnings from external headers
#pragma warning(push, 0)
#include <Windows.h>
#pragma warning(pop)

#include <iostream>
#include <sstream>
#include <fstream>

///////////////////////////////////////////////////////////////////////////////
// Helper Functions
///////////////////////////////////////////////////////////////////////////////

// NOTE: Export functions commented out - currently unused but may be useful for future debugging
// Uncomment if OBJ export functionality is needed

/*
// Export mesh to OBJ file for visualization/debugging
static bool exportMeshToOBJ(const std::string& filename, 
                           const std::vector<float>& mesh, 
                           int width, int height,
                           bool isRGBFormat) {
    std::ofstream file(filename);
    if (!file.is_open()) {
        std::cerr << "ERROR: Failed to create OBJ file: " << filename << std::endl;
        return false;
    }

    file << "# Decimated warp mesh exported from warp-blend-mpcdi\n";
    file << "# Vertices: " << (width * height) << "\n";
    file << "# Grid size: " << width << "x" << height << "\n";
    file << "# Format: " << (isRGBFormat ? "RGB (3 floats)" : "XY (2 floats)") << "\n\n";

    int floatsPerVertex = isRGBFormat ? 3 : 2;

    // Write vertices (normalized coordinates mapped to 3D space for visualization)
    // Y-axis: Invert to match screen coordinates (0=top instead of MPCDI's 0=bottom)
    // This way the OBJ matches how it appears on screen
    for (int i = 0; i < width * height; ++i) {
        int idx = i * floatsPerVertex;
        float normX = mesh[idx];
        float normY = 1.0f - mesh[idx + 1];  // Invert Y for screen coordinates (0=top)
        
        // Map to 3D: spread out in X-Y plane, Z=0 (like a screen viewed from above)
        float x = normX * 10.0f;
        float y = normY * 10.0f;
        float z = 0.0f;
        
        file << "v " << x << " " << y << " " << z << "\n";
    }
    file << "\n";

    // Write faces (quads as two triangles)
    for (int y = 0; y < height - 1; ++y) {
        for (int x = 0; x < width - 1; ++x) {
            int v0 = y * width + x + 1;         // OBJ indices start at 1
            int v1 = y * width + x + 1 + 1;
            int v2 = (y + 1) * width + x + 1 + 1;
            int v3 = (y + 1) * width + x + 1;

            // Two triangles per quad
            file << "f " << v0 << " " << v1 << " " << v2 << "\n";
            file << "f " << v0 << " " << v2 << " " << v3 << "\n";
        }
    }

    file.close();
    std::cout << "  Exported mesh to: " << filename << std::endl;
    return true;
}

// Export warp vertices to separate OBJ files for debugging
// Creates 3 files: scanout coords, texture coords, and normalized grid
// Note: This exports the triangle list directly
static void exportWarpVerticesToOBJ(const std::string& baseFilename,
                                   const std::vector<float>& vertices,
                                   int gridWidth, int gridHeight) {
    if (vertices.empty() || gridWidth < 2 || gridHeight < 2) {
        return;
    }

    std::cout << "\n  Exporting warp mesh to OBJ files for debugging..." << std::endl;

    // Extract coordinates from triangle list vertices
    // Format: [scanoutX, scanoutY, desktopU, desktopV, r, q] per vertex
    int totalVerts = static_cast<int>(vertices.size() / 6);
    int totalTriangles = totalVerts / 3;
    
    std::cout << "    Total vertices: " << totalVerts << " (" << totalTriangles << " triangles)" << std::endl;
    std::cout << "    Grid dimensions: " << gridWidth << "x" << gridHeight << std::endl;

    // Write scanout coordinates (projector pixels)
    {
        std::string filename = baseFilename + "_scanout.obj";
        std::ofstream file(filename);
        if (file.is_open()) {
            file << "# Scanout coordinates (where pixels appear on projector)\n";
            file << "# Triangle list with " << totalTriangles << " triangles\n";
            file << "# Original grid dimensions: " << gridWidth << "x" << gridHeight << "\n\n";

            // Write all vertices
            for (int i = 0; i < totalVerts; i++) {
                float x = vertices[i * 6 + 0];  // scanoutX
                float y = vertices[i * 6 + 1];  // scanoutY
                file << "v " << x << " " << y << " 0.0\n";
            }
            file << "\n";

            // Write triangles (every 3 vertices forms a triangle)
            for (int i = 0; i < totalTriangles; i++) {
                int v0 = i * 3 + 1;  // OBJ indices are 1-based
                int v1 = i * 3 + 2;
                int v2 = i * 3 + 3;
                file << "f " << v0 << " " << v1 << " " << v2 << "\n";
            }
            file.close();
            std::cout << "    ✓ Scanout coords: " << filename << std::endl;
        }
    }

    // Write texture coordinates (desktop pixels)
    {
        std::string filename = baseFilename + "_texture.obj";
        std::ofstream file(filename);
        if (file.is_open()) {
            file << "# Texture coordinates (desktop pixels to sample from)\n";
            file << "# Triangle list with " << totalTriangles << " triangles\n";
            file << "# Original grid dimensions: " << gridWidth << "x" << gridHeight << "\n\n";

            for (int i = 0; i < totalVerts; i++) {
                float u = vertices[i * 6 + 2];  // desktopU
                float v = vertices[i * 6 + 3];  // desktopV
                file << "v " << u << " " << v << " 0.0\n";
            }
            file << "\n";

            for (int i = 0; i < totalTriangles; i++) {
                int v0 = i * 3 + 1;
                int v1 = i * 3 + 2;
                int v2 = i * 3 + 3;
                file << "f " << v0 << " " << v1 << " " << v2 << "\n";
            }
            file.close();
            std::cout << "    ✓ Texture coords: " << filename << std::endl;
        }
    }

    // Write as wireframe for debugging
    {
        std::string filename = baseFilename + "_wireframe.obj";
        std::ofstream file(filename);
        if (file.is_open()) {
            file << "# Wireframe visualization\n";
            file << "# Shows triangle edges\n\n";

            for (int i = 0; i < totalVerts; i++) {
                float x = vertices[i * 6 + 0];
                float y = vertices[i * 6 + 1];
                file << "v " << x << " " << y << " 0.0\n";
            }
            file << "\n";

            // Draw triangle edges as lines
            for (int i = 0; i < totalTriangles; i++) {
                int v0 = i * 3 + 1;
                int v1 = i * 3 + 2;
                int v2 = i * 3 + 3;
                file << "l " << v0 << " " << v1 << "\n";
                file << "l " << v1 << " " << v2 << "\n";
                file << "l " << v2 << " " << v0 << "\n";
            }
            file.close();
            std::cout << "    ✓ Wireframe: " << filename << std::endl;
        }
    }
}
*/

///////////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
///////////////////////////////////////////////////////////////////////////////

NVAPIWrapper::NVAPIWrapper()
    : m_initialized(false)
    , m_exportOBJ(false)
{
}

NVAPIWrapper::~NVAPIWrapper()
{
    shutdown();
}

///////////////////////////////////////////////////////////////////////////////
// 1. Initialization
///////////////////////////////////////////////////////////////////////////////

bool NVAPIWrapper::initialize()
{
    if (m_initialized) {
        return true; // Already initialized
    }

    NvAPI_Status status = NvAPI_Initialize();
    if (status != NVAPI_OK) {
        setError("Failed to initialize NVAPI", status);
        return false;
    }

    m_initialized = true;
    m_lastError.clear();
    
    return true;
}

void NVAPIWrapper::shutdown()
{
    if (!m_initialized) {
        return;
    }

    // Remove warp/blend from all displays before shutdown
    for (const auto& display : m_displays) {
        if (display.hasWarp || display.hasBlend) {
            removeWarpAndBlend(display.displayId);
        }
    }

    // Clear all data
    m_gpuHandles.clear();
    m_displays.clear();

    // Note: NvAPI_Unload() is available but not required
    // The library will clean up automatically
    
    m_initialized = false;
}

///////////////////////////////////////////////////////////////////////////////
// 2. GPU and Display Enumeration
///////////////////////////////////////////////////////////////////////////////

int NVAPIWrapper::enumerateGPUs()
{
    if (!m_initialized) {
        setError("NVAPI not initialized");
        return 0;
    }

    m_gpuHandles.clear();

    NvPhysicalGpuHandle gpuHandles[NVAPI_MAX_PHYSICAL_GPUS];
    NvU32 gpuCount = 0;

    NvAPI_Status status = NvAPI_EnumPhysicalGPUs(gpuHandles, &gpuCount);
    if (status != NVAPI_OK) {
        setError("Failed to enumerate GPUs", status);
        return 0;
    }

    // Copy handles to our vector
    m_gpuHandles.clear();
    for (NvU32 i = 0; i < gpuCount; i++) {
        m_gpuHandles.push_back(gpuHandles[i]);
    }

    return static_cast<int>(gpuCount);
}

int NVAPIWrapper::enumerateDisplays()
{
    if (!m_initialized) {
        setError("NVAPI not initialized");
        return 0;
    }

    if (m_gpuHandles.empty()) {
        setError("No GPUs enumerated. Call enumerateGPUs() first");
        return 0;
    }

    m_displays.clear();

    // Enumerate displays on each GPU
    for (size_t gpuIndex = 0; gpuIndex < m_gpuHandles.size(); gpuIndex++) {
        NvPhysicalGpuHandle gpuHandle = m_gpuHandles[gpuIndex];

        // First call: get display count
        NvU32 dispIdCount = 0;
        NvAPI_Status status = NvAPI_GPU_GetConnectedDisplayIds(gpuHandle, nullptr, &dispIdCount, 0);
        
        if (status != NVAPI_OK || dispIdCount == 0) {
            // No displays on this GPU, continue to next
            continue;
        }

        // Allocate array for display IDs
        NV_GPU_DISPLAYIDS* dispIds = new NV_GPU_DISPLAYIDS[dispIdCount];
        dispIds[0].version = NV_GPU_DISPLAYIDS_VER;

        // Second call: get actual display IDs
        status = NvAPI_GPU_GetConnectedDisplayIds(gpuHandle, dispIds, &dispIdCount, 0);
        if (status != NVAPI_OK) {
            delete[] dispIds;
            setError("Failed to get connected display IDs", status);
            continue;
        }

        // Process each active display
        for (NvU32 i = 0; i < dispIdCount; i++) {
            if (!dispIds[i].isActive) {
                continue; // Skip inactive displays
            }

            DisplayInfo info;
            info.displayId = dispIds[i].displayId;
            info.gpuHandle = gpuHandle;
            info.isActive = true;

            // Query full configuration for this display
            if (queryDisplayConfiguration(info.displayId, info)) {
                m_displays.push_back(info);
            }
        }

        delete[] dispIds;
    }

    return static_cast<int>(m_displays.size());
}

const DisplayInfo* NVAPIWrapper::getDisplay(int index) const
{
    if (index < 0 || index >= static_cast<int>(m_displays.size())) {
        return nullptr;
    }
    return &m_displays[static_cast<size_t>(index)];
}

const DisplayInfo* NVAPIWrapper::getDisplayById(NvU32 displayId) const
{
    for (const auto& display : m_displays) {
        if (display.displayId == displayId) {
            return &display;
        }
    }
    return nullptr;
}

///////////////////////////////////////////////////////////////////////////////
// 3. Display Configuration Query
///////////////////////////////////////////////////////////////////////////////

bool NVAPIWrapper::queryDisplayConfiguration(NvU32 displayId, DisplayInfo& outInfo)
{
    if (!m_initialized) {
        setError("NVAPI not initialized");
        return false;
    }

    // Query scanout configuration
    if (!queryScanoutConfiguration(displayId, outInfo)) {
        return false;
    }

    // Query OS coordinates
    if (!queryOSCoordinates(displayId, outInfo)) {
        return false;
    }

    return true;
}

bool NVAPIWrapper::queryScanoutConfiguration(NvU32 displayId, DisplayInfo& info)
{
    // Match WarpBlendSample exactly: call BOTH functions
    // First get basic configuration (gets x,y position)
    NvAPI_Status status = NvAPI_GPU_GetScanoutConfiguration(
        displayId, 
        &info.desktopRect, 
        &info.scanoutRect
    );

    if (status != NVAPI_OK) {
        setError("Failed to get scanout configuration", status);
        return false;
    }

    // Then get extended configuration to update width/height and get viewport
    NV_SCANOUT_INFORMATION scanoutInfo;
    memset(&scanoutInfo, 0, sizeof(scanoutInfo));
    scanoutInfo.version = NV_SCANOUT_INFORMATION_VER;

    status = NvAPI_GPU_GetScanoutConfigurationEx(displayId, &scanoutInfo);
    if (status == NVAPI_OK) {
        // Extended info available - update width/height only (keep x,y from first call)
        info.scanoutRect.sWidth = static_cast<NvS32>(scanoutInfo.targetDisplayWidth);
        info.scanoutRect.sHeight = static_cast<NvS32>(scanoutInfo.targetDisplayHeight);
        info.viewportRect = scanoutInfo.targetViewportRect;
    } else {
        // Extended info not available - viewport equals scanout
        info.viewportRect = info.scanoutRect;
    }

    return true;
}

bool NVAPIWrapper::queryOSCoordinates(NvU32 displayId, DisplayInfo& info)
{
    // Note: WarpBlendSample uses NvAPI_DISP_GetDisplayHandleFromDisplayId
    // and NvAPI_GetAssociatedNvidiaDisplayName + EnumDisplaySettingsA to get true OS coordinates.
    // These functions may not be available in all NVAPI SDK versions.
    //
    // For now, assume OS rect matches desktop rect (works in most cases).
    
    info.osRect = info.desktopRect;
    info.displayName = "Display_" + std::to_string(displayId);
    
    return true;
}

int NVAPIWrapper::updateDisplayConfigurations()
{
    int successCount = 0;

    for (auto& display : m_displays) {
        if (queryDisplayConfiguration(display.displayId, display)) {
            successCount++;
        }
    }

    return successCount;
}

///////////////////////////////////////////////////////////////////////////////
// 4. Warp Application
///////////////////////////////////////////////////////////////////////////////

bool NVAPIWrapper::applyWarp(NvU32 displayId, const MPCDIRegion& region)
{
    if (!m_initialized) {
        setError("NVAPI not initialized");
        return false;
    }

    if (!region.hasWarpMesh()) {
        setError("Region has no warp mesh data");
        return false;
    }

    // Get display information
    const DisplayInfo* displayInfo = getDisplayById(displayId);
    if (!displayInfo) {
        setError("Display not found: " + std::to_string(displayId));
        return false;
    }

    // EXR format stores normalized UV coordinates directly
    // NVAPI expects triangles in format: [x, y, u, v, r, q] per vertex
    // We convert the grid to a triangle list
    
    int meshWidth = region.meshWidth;
    int meshHeight = region.meshHeight;
    const std::vector<float>& warpMesh = region.warpMesh;
    
    if (meshWidth < 2 || meshHeight < 2) {
        setError("Warp mesh too small (need at least 2x2)");
        return false;
    }

    std::cout << "  Mesh resolution: " << meshWidth << "x" << meshHeight 
              << " (" << (meshWidth * meshHeight) << " vertices)" << std::endl;

    // Get coordinate system information
    const NvSBox& desktopRect = displayInfo->desktopRect;
    const NvSBox& scanoutRect = displayInfo->scanoutRect;
    const NvSBox& osRect = displayInfo->osRect;
    
    // Log coordinate rectangles for debugging
    std::cerr << "DEBUG: Coordinate rectangles for display 0x" << std::hex << displayId << std::dec << ":\n"
              << "  Desktop: x=" << desktopRect.sX << " y=" << desktopRect.sY 
              << " w=" << desktopRect.sWidth << " h=" << desktopRect.sHeight << "\n"
              << "  Scanout: x=" << scanoutRect.sX << " y=" << scanoutRect.sY 
              << " w=" << scanoutRect.sWidth << " h=" << scanoutRect.sHeight << "\n"
              << "  OS:      x=" << osRect.sX << " y=" << osRect.sY 
              << " w=" << osRect.sWidth << " h=" << osRect.sHeight << "\n" << std::flush;

    // Helper lambda to get vertex from EXR grid
    // EXR format: 3 floats per pixel (R,G,B) = U,V texture coordinates + unused
    auto getVertex = [&](int x, int y, std::vector<float>& outVerts) {
        int idx = (y * meshWidth + x) * 3;  // 3 floats per pixel in EXR
        
        if (idx + 2 >= static_cast<int>(warpMesh.size())) {
            return false;
        }

        float texU = warpMesh[static_cast<size_t>(idx)];      // R channel = U texture coordinate (0-1)
        float texV = warpMesh[static_cast<size_t>(idx) + 1];  // G channel = V texture coordinate (0-1)
        // Blue channel is unused or used for blend (if --blend flag)
        
        // SCANOUT COORDINATES (x,y): WHERE the pixel appears on the projector
        // Based on grid position - maps grid to scanout region
        float gridNormX = static_cast<float>(x) / static_cast<float>(meshWidth - 1);
        float gridNormY = static_cast<float>(y) / static_cast<float>(meshHeight - 1);
        
        float scanoutX = static_cast<float>(scanoutRect.sX) + gridNormX * static_cast<float>(scanoutRect.sWidth);
        float scanoutY = static_cast<float>(scanoutRect.sY) + gridNormY * static_cast<float>(scanoutRect.sHeight);
        
        // Handle invalid UV coordinates: use identity mapping
        if (!std::isfinite(texU) || !std::isfinite(texV)) {
            texU = gridNormX;  // Fallback to grid position (no warp)
            texV = gridNormY;
        }
        
        // Clamp UV to valid range [0, 1]
        texU = (std::max)(0.0f, (std::min)(1.0f, texU));
        texV = (std::max)(0.0f, (std::min)(1.0f, texV));
        
        // Convert normalized [0,1] UV to desktop pixel coordinates
        // Invert V since pfm_to_exr generates Y-inverted EXR data
        float desktopU = static_cast<float>(desktopRect.sX) + texU * static_cast<float>(desktopRect.sWidth);
        float desktopV = static_cast<float>(desktopRect.sY) + (1.0f - texV) * static_cast<float>(desktopRect.sHeight);

        outVerts.push_back(scanoutX);
        outVerts.push_back(scanoutY);
        outVerts.push_back(desktopU);
        outVerts.push_back(desktopV);
        outVerts.push_back(0.0f);  // r (perspective correction, typically 0)
        outVerts.push_back(1.0f);  // q (perspective correction, typically 1)
        
        return true;
    };

    // Convert grid to triangle list
    // Each quad (grid cell) becomes 2 triangles
    // Triangle list: (W-1)×(H-1)×2 triangles = (W-1)×(H-1)×6 vertices
    std::vector<float> vertices;
    int quadsX = meshWidth - 1;
    int quadsY = meshHeight - 1;
    int triangleCount = quadsX * quadsY * 2;
    int totalVertices = triangleCount * 3;
    vertices.reserve(static_cast<size_t>(totalVertices) * 6);

    for (int y = 0; y < quadsY; y++) {
        for (int x = 0; x < quadsX; x++) {
            // Quad corners: TL, TR, BL, BR
            int tl_x = x,     tl_y = y;
            int tr_x = x + 1, tr_y = y;
            int bl_x = x,     bl_y = y + 1;
            int br_x = x + 1, br_y = y + 1;

            // Triangle 1: TL, TR, BL (CCW)
            if (!getVertex(tl_x, tl_y, vertices)) {
                setError("Failed to read warp mesh vertex");
                return false;
            }
            if (!getVertex(tr_x, tr_y, vertices)) {
                setError("Failed to read warp mesh vertex");
                return false;
            }
            if (!getVertex(bl_x, bl_y, vertices)) {
                setError("Failed to read warp mesh vertex");
                return false;
            }

            // Triangle 2: TR, BR, BL (CCW)
            if (!getVertex(tr_x, tr_y, vertices)) {
                setError("Failed to read warp mesh vertex");
                return false;
            }
            if (!getVertex(br_x, br_y, vertices)) {
                setError("Failed to read warp mesh vertex");
                return false;
            }
            if (!getVertex(bl_x, bl_y, vertices)) {
                setError("Failed to read warp mesh vertex");
                return false;
            }
        }
    }

    int vertexCount = static_cast<int>(vertices.size() / 6);
    
    // Log sample vertices for debugging (first 3, middle 3, last 3)
    if (vertexCount >= 3) {
        std::cerr << "DEBUG: Sample vertices:\n";
        std::cerr << "  First 3:\n";
        for (int i = 0; i < 3 && i < vertexCount; ++i) {
            size_t idx = static_cast<size_t>(i) * 6;
            std::cerr << "    [" << i << "]: x=" << vertices[idx + 0] 
                    << " y=" << vertices[idx + 1]
                    << " u=" << vertices[idx + 2] 
                    << " v=" << vertices[idx + 3] << "\n";
        }
        if (vertexCount > 6) {
            int mid = vertexCount / 2;
            std::cerr << "  Middle 3:\n";
            for (int i = mid - 1; i <= mid + 1 && i < vertexCount; ++i) {
                size_t idx = static_cast<size_t>(i) * 6;
                std::cerr << "    [" << i << "]: x=" << vertices[idx + 0] 
                        << " y=" << vertices[idx + 1]
                        << " u=" << vertices[idx + 2] 
                        << " v=" << vertices[idx + 3] << "\n";
            }
        }
        std::cerr << std::flush;
    }
    
    // Log final mesh info (triangle list format)
    std::cout << "  Mesh format: Triangle list (" << meshWidth << "x" << meshHeight 
              << " grid -> " << (quadsX * quadsY) << " quads -> " << vertexCount << " vertices / 3 = " << (vertexCount / 3) << " triangles)" << std::endl;

    // Store vertices in member variable to keep them alive
    // CRITICAL: The vertices pointer must remain valid after this function returns!
    m_warpVertices = std::move(vertices);

    // Prepare warp data structure
    NV_SCANOUT_WARPING_DATA warpingData;
    memset(&warpingData, 0, sizeof(warpingData));
    warpingData.version = NV_SCANOUT_WARPING_VER;
    warpingData.numVertices = vertexCount;
    warpingData.vertexFormat = NV_GPU_WARPING_VERTICE_FORMAT_TRIANGLES_XYUVRQ;  // Use triangle list for better control
    warpingData.textureRect = const_cast<NvSBox*>(&osRect);  // Use OS rect like working examples
    warpingData.vertices = m_warpVertices.data(); // Use persistent storage

    // Apply warp to display
    int maxNumVertices = 0;
    int sticky = 0; // Output: tells us if driver keeps settings across reboot
    
    NvAPI_Status status = NvAPI_GPU_SetScanoutWarping(
        displayId, 
        &warpingData, 
        &maxNumVertices, 
        &sticky
    );

    if (status != NVAPI_OK) {
        std::ostringstream oss;
        oss << "Failed to apply warp (grid: " << meshWidth << "x" << meshHeight
            << ", triangleVerts: " << vertexCount 
            << ", max: " << maxNumVertices << ")";
        setError(oss.str(), status);
        return false;
    }
    
    // Verify warp was actually applied
    NV_SCANOUT_WARPING_STATE_DATA warpState;
    memset(&warpState, 0, sizeof(warpState));
    warpState.version = NV_SCANOUT_WARPING_STATE_VER;
    
    status = NvAPI_GPU_GetScanoutWarpingState(displayId, &warpState);
    if (status == NVAPI_OK && warpState.bEnabled == 0) {
        setError("Warp was set but driver reports it's not enabled - likely rejected by hardware");
        return false;
    }

    // Update display status
    for (auto& display : m_displays) {
        if (display.displayId == displayId) {
            display.hasWarp = true;
            break;
        }
    }

    return true;
}

///////////////////////////////////////////////////////////////////////////////
// Apply warp from direct UV coordinates (EXR or other pre-calculated format)
///////////////////////////////////////////////////////////////////////////////

bool NVAPIWrapper::applyWarpFromUV(NvU32 displayId, int width, int height,
                                   const float* uvData, const float* /* alphaData */)
{
    if (!m_initialized) {
        setError("NVAPI not initialized");
        return false;
    }

    if (!uvData || width < 2 || height < 2) {
        setError("Invalid UV data or dimensions");
        return false;
    }

    // Get display information
    const DisplayInfo* displayInfo = getDisplayById(displayId);
    if (!displayInfo) {
        setError("Display not found: " + std::to_string(displayId));
        return false;
    }

    std::cout << "\nApplying warp from UV map: " << width << "x" << height << std::endl;

    // Get scanout configuration
    NvSBox desktopRect, scanoutRect, osRect, viewportRect;
    if (!queryScanoutConfiguration(displayId, 
            const_cast<DisplayInfo&>(*displayInfo))) {
        return false;
    }
    
    desktopRect = displayInfo->desktopRect;
    scanoutRect = displayInfo->scanoutRect;
    osRect = displayInfo->osRect;
    viewportRect = displayInfo->viewportRect;

    int displayWidth = scanoutRect.sWidth;
    int displayHeight = scanoutRect.sHeight;

    std::cout << "  Display resolution: " << displayWidth << "x" << displayHeight << std::endl;

    // Handle resolution mismatch (scaling/cropping)
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    int offsetX = 0;
    int offsetY = 0;

    if (width != displayWidth || height != displayHeight) {
        std::cout << "  UV map resolution differs from display - applying scaling/cropping" << std::endl;
        
        // Calculate scale factor (upscale smaller dimension to match display aspect)
        // Note: Currently using simple scaling - aspect ratio calculations reserved for future use
        
        if (width < displayWidth && height < displayHeight) {
            // UV map is smaller - upscale and crop
            float scaleFactorX = static_cast<float>(displayWidth) / static_cast<float>(width);
            float scaleFactorY = static_cast<float>(displayHeight) / static_cast<float>(height);
            float scaleFactor = (std::max)(scaleFactorX, scaleFactorY);  // Scale to cover
            
            int scaledWidth = static_cast<int>(static_cast<float>(width) * scaleFactor);
            int scaledHeight = static_cast<int>(static_cast<float>(height) * scaleFactor);
            
            // Center the scaled map
            offsetX = (scaledWidth - displayWidth) / 2;
            offsetY = (scaledHeight - displayHeight) / 2;
            
            scaleX = scaleFactor;
            scaleY = scaleFactor;
            
            std::cout << "    Upscaling " << width << "x" << height 
                      << " -> " << scaledWidth << "x" << scaledHeight << std::endl;
            std::cout << "    Crop offset: (" << offsetX << ", " << offsetY << ")" << std::endl;
        } else {
            // UV map is larger or mixed - crop/fit
            offsetX = (width - displayWidth) / 2;
            offsetY = (height - displayHeight) / 2;
            
            std::cout << "    Cropping to center region" << std::endl;
            std::cout << "    Offset: (" << offsetX << ", " << offsetY << ")" << std::endl;
        }
    }

    // No decimation for EXR - use the resolution as-is
    // User should pre-scale the EXR to desired resolution using exr_resize.exe
    int finalWidth = width;
    int finalHeight = height;
    std::vector<float> workingUV(uvData, uvData + width * height * 2);  // Copy UV data

    std::cout << "  Final mesh size: " << finalWidth << "x" << finalHeight << std::endl;

    // Build triangle strip vertices
    // For each grid position, compute:
    // - x,y = scanout position (where pixel appears on display)
    // - u,v = texture coordinate from UV map (scaled to desktop dimensions)
    // Skip vertices with NaN UV values
    
    auto isValidVertex = [&](int x, int y) -> bool {
        int idx = (y * finalWidth + x) * 2;
        if (idx + 1 >= static_cast<int>(workingUV.size())) {
            return false;
        }
        float texU = workingUV[static_cast<size_t>(idx)];
        float texV = workingUV[static_cast<size_t>(idx) + 1];
        return !std::isnan(texU) && !std::isnan(texV);
    };
    
    auto getVertex = [&](int x, int y, std::vector<float>& outVerts) -> bool {
        int idx = (y * finalWidth + x) * 2;
        if (idx + 1 >= static_cast<int>(workingUV.size())) {
            return false;
        }

        // Texture coordinates from UV map (normalized [0,1])
        float texU = workingUV[static_cast<size_t>(idx)];
        float texV = workingUV[static_cast<size_t>(idx) + 1];
        
        // Skip NaN vertices
        if (std::isnan(texU) || std::isnan(texV)) {
            return false;
        }

        // Grid position in [0,1] normalized space
        float gridNormX = static_cast<float>(x) / static_cast<float>(finalWidth - 1);
        float gridNormY = static_cast<float>(y) / static_cast<float>(finalHeight - 1);
        
        // Scanout coordinates (where pixel appears on projector)
        float scanoutX = static_cast<float>(scanoutRect.sX) + gridNormX * static_cast<float>(scanoutRect.sWidth);
        float scanoutY = static_cast<float>(scanoutRect.sY) + gridNormY * static_cast<float>(scanoutRect.sHeight);
        
        // Apply scaling and cropping
        // Map grid position to original UV map space, accounting for scale/offset
        if (scaleX != 1.0f || scaleY != 1.0f || offsetX != 0 || offsetY != 0) {
            // Calculate position in scaled/cropped space
            float scaledX = gridNormX * static_cast<float>(displayWidth);
            float scaledY = gridNormY * static_cast<float>(displayHeight);
            
            // Map back to original UV space
            float origX = (scaledX + static_cast<float>(offsetX)) / scaleX;
            float origY = (scaledY + static_cast<float>(offsetY)) / scaleY;
            
            // Normalize to [0,1] and sample UV map
            float uvX = origX / static_cast<float>(width);
            float uvY = origY / static_cast<float>(height);
            
            // Clamp to valid range
            uvX = (std::max)(0.0f, (std::min)(1.0f, uvX));
            uvY = (std::max)(0.0f, (std::min)(1.0f, uvY));
            
            // Bilinear sample from UV map
            int ux = static_cast<int>(uvX * static_cast<float>(width - 1));
            int uy = static_cast<int>(uvY * static_cast<float>(height - 1));
            ux = (std::max)(0, (std::min)(width - 1, ux));
            uy = (std::max)(0, (std::min)(height - 1, uy));
            
            int sampleIdx = (uy * width + ux) * 2;
            texU = uvData[sampleIdx];
            texV = uvData[sampleIdx + 1];
            
            // Check again after sampling
            if (std::isnan(texU) || std::isnan(texV)) {
                return false;
            }
        }
        
        // Convert normalized UV [0,1] to desktop pixel coordinates
        // Note: Invert V coordinate (flip vertically) for applyWarpFromUV path
        // This is different from applyWarp which uses MPCDI data directly
        float desktopU = static_cast<float>(desktopRect.sX) + texU * static_cast<float>(desktopRect.sWidth);
        float desktopV = static_cast<float>(desktopRect.sY) + (1.0f - texV) * static_cast<float>(desktopRect.sHeight);

        outVerts.push_back(scanoutX);
        outVerts.push_back(scanoutY);
        outVerts.push_back(desktopU);
        outVerts.push_back(desktopV);
        outVerts.push_back(0.0f);  // r
        outVerts.push_back(1.0f);  // q
        
        return true;
    };

    // Build triangle list (not strip) - simpler and handles NaN gaps cleanly
    // Each quad becomes 2 triangles (6 vertices total)
    std::vector<float> vertices;
    vertices.reserve(static_cast<size_t>(finalWidth) * static_cast<size_t>(finalHeight) * 6 * 6);  // Estimate: 2 triangles per quad * 3 verts * 6 floats

    int skippedQuads = 0;
    int addedQuads = 0;
    
    for (int y = 0; y < finalHeight - 1; y++) {
        for (int x = 0; x < finalWidth - 1; x++) {
            // Check if all 4 corners of this quad are valid
            bool v0Valid = isValidVertex(x, y);         // Top-left
            bool v1Valid = isValidVertex(x + 1, y);     // Top-right
            bool v2Valid = isValidVertex(x, y + 1);     // Bottom-left
            bool v3Valid = isValidVertex(x + 1, y + 1); // Bottom-right
            
            if (v0Valid && v1Valid && v2Valid && v3Valid) {
                // All 4 corners valid - add 2 triangles
                // Triangle 1: v0, v1, v2 (top-left, top-right, bottom-left)
                if (getVertex(x, y, vertices) &&
                    getVertex(x + 1, y, vertices) &&
                    getVertex(x, y + 1, vertices)) {
                    
                    // Triangle 2: v1, v3, v2 (top-right, bottom-right, bottom-left)
                    getVertex(x + 1, y, vertices);
                    getVertex(x + 1, y + 1, vertices);
                    getVertex(x, y + 1, vertices);
                    
                    addedQuads++;
                }
            } else {
                // Skip this quad - has NaN vertices
                skippedQuads++;
            }
        }
    }

    int totalVertices = static_cast<int>(vertices.size() / 6);
    int totalTriangles = totalVertices / 3;
    
    std::cout << "  Total vertices: " << totalVertices << " (" << totalTriangles << " triangles)" << std::endl;
    std::cout << "  Valid quads: " << addedQuads << std::endl;
    if (skippedQuads > 0) {
        std::cout << "  Skipped quads with NaN: " << skippedQuads << std::endl;
    }

    // Export debug OBJ files if enabled
    /* Disabled - export functions commented out
    if (m_exportOBJ) {
        std::cout << "  Exporting debug OBJ files..." << std::endl;
        exportWarpVerticesToOBJ("warp_mesh", vertices, finalWidth, finalHeight);
    }
    */

    // Apply warp using NVAPI
    m_warpVertices = vertices;

    NV_SCANOUT_WARPING_DATA warpingData;
    memset(&warpingData, 0, sizeof(warpingData));
    warpingData.version = NV_SCANOUT_WARPING_VER;
    warpingData.numVertices = totalVertices;
    warpingData.vertices = m_warpVertices.data();
    warpingData.vertexFormat = NV_GPU_WARPING_VERTICE_FORMAT_TRIANGLES_XYUVRQ;  // Triangle list (not strip)
    warpingData.textureRect = &osRect;

    int maxNumVertices = 0;
    int sticky = 0;

    NvAPI_Status status = NvAPI_GPU_SetScanoutWarping(
        displayId,
        &warpingData,
        &maxNumVertices,
        &sticky
    );

    if (status != NVAPI_OK) {
        setError("Failed to apply warp from UV", status);
        return false;
    }

    std::cout << "✓ Warp applied successfully from UV map" << std::endl;
    
    for (auto& display : m_displays) {
        if (display.displayId == displayId) {
            display.hasWarp = true;
            break;
        }
    }

    return true;
}

bool NVAPIWrapper::removeWarp(NvU32 displayId)
{
    if (!m_initialized) {
        setError("NVAPI not initialized");
        return false;
    }

    // To disable warp, set vertices to NULL and numVertices to 0
    NV_SCANOUT_WARPING_DATA warpingData;
    memset(&warpingData, 0, sizeof(warpingData));
    warpingData.version = NV_SCANOUT_WARPING_VER;
    warpingData.numVertices = 0;
    warpingData.vertexFormat = NV_GPU_WARPING_VERTICE_FORMAT_TRIANGLES_XYUVRQ;
    warpingData.textureRect = nullptr;
    warpingData.vertices = nullptr;

    int maxNumVertices = 0;
    int sticky = 0;

    NvAPI_Status status = NvAPI_GPU_SetScanoutWarping(
        displayId, 
        &warpingData, 
        &maxNumVertices, 
        &sticky
    );

    if (status != NVAPI_OK) {
        setError("Failed to remove warp", status);
        return false;
    }

    // Update display status
    for (auto& display : m_displays) {
        if (display.displayId == displayId) {
            display.hasWarp = false;
            break;
        }
    }

    return true;
}

///////////////////////////////////////////////////////////////////////////////
// 5. Blend Application
///////////////////////////////////////////////////////////////////////////////

bool NVAPIWrapper::applyBlend(NvU32 displayId, const MPCDIRegion& region)
{
    if (!m_initialized) {
        setError("NVAPI not initialized");
        return false;
    }

    if (!region.hasBlendMap()) {
        setError("Region has no blend map data");
        return false;
    }

    // MPCDI blend map is stored as PNG with RGBA channels
    // We need to convert to NVAPI intensity texture format (RGB floats)
    // The alpha channel in the PNG represents the blend intensity
    
    int width = region.blendWidth;
    int height = region.blendHeight;
    int channels = region.blendChannels;
    
    if (width <= 0 || height <= 0) {
        setError("Invalid blend map dimensions");
        return false;
    }

    // NVAPI expects RGB float texture (3 floats per pixel)
    // We'll use the alpha channel (if available) or grayscale intensity
    int pixelCount = width * height;
    std::vector<float> intensityTexture(static_cast<size_t>(pixelCount) * 3);  // RGB floats

    if (channels == 4) {
        // RGBA format - use alpha channel for intensity
        for (int i = 0; i < pixelCount; i++) {
            int srcIdx = i * 4;
            int dstIdx = i * 3;
            
            // Get alpha value (0-255) and convert to float (0.0-1.0)
            float alpha = static_cast<float>(region.blendMap[static_cast<size_t>(srcIdx) + 3]) / 255.0f;
            
            // Set RGB all to same intensity value (grayscale)
            intensityTexture[static_cast<size_t>(dstIdx) + 0] = alpha;  // R
            intensityTexture[static_cast<size_t>(dstIdx) + 1] = alpha;  // G
            intensityTexture[static_cast<size_t>(dstIdx) + 2] = alpha;  // B
        }
    } else if (channels == 3) {
        // RGB format - convert to grayscale intensity
        for (int i = 0; i < pixelCount; i++) {
            int srcIdx = i * 3;
            int dstIdx = i * 3;
            
            // Average RGB to get intensity
            float r = static_cast<float>(region.blendMap[static_cast<size_t>(srcIdx) + 0]) / 255.0f;
            float g = static_cast<float>(region.blendMap[static_cast<size_t>(srcIdx) + 1]) / 255.0f;
            float b = static_cast<float>(region.blendMap[static_cast<size_t>(srcIdx) + 2]) / 255.0f;
            float intensity = (r + g + b) / 3.0f;
            
            intensityTexture[static_cast<size_t>(dstIdx) + 0] = intensity;
            intensityTexture[static_cast<size_t>(dstIdx) + 1] = intensity;
            intensityTexture[static_cast<size_t>(dstIdx) + 2] = intensity;
        }
    } else if (channels == 1) {
        // Grayscale format
        for (int i = 0; i < pixelCount; i++) {
            float intensity = static_cast<float>(region.blendMap[static_cast<size_t>(i)]) / 255.0f;
            int dstIdx = i * 3;
            
            intensityTexture[static_cast<size_t>(dstIdx) + 0] = intensity;
            intensityTexture[static_cast<size_t>(dstIdx) + 1] = intensity;
            intensityTexture[static_cast<size_t>(dstIdx) + 2] = intensity;
        }
    } else {
        setError("Unsupported blend map channel count: " + std::to_string(channels));
        return false;
    }

    // Prepare intensity data structure
    NV_SCANOUT_INTENSITY_DATA intensityData;
    memset(&intensityData, 0, sizeof(intensityData));
    intensityData.version = NV_SCANOUT_INTENSITY_DATA_VER;
    intensityData.width = static_cast<NvU32>(width);
    intensityData.height = static_cast<NvU32>(height);
    
    // Store blend data in member variable to keep it alive
    // CRITICAL: The texture pointer must remain valid after this function returns!
    m_blendData.resize(intensityTexture.size() * sizeof(float));
    memcpy(m_blendData.data(), intensityTexture.data(), m_blendData.size());
    
    intensityData.blendingTexture = reinterpret_cast<float*>(m_blendData.data());
    intensityData.offsetTexture = nullptr;      // Optional offset texture (not used)
    intensityData.offsetTexChannels = 0;        // No offset texture

    int sticky = 1; // CRITICAL: Set sticky=1 to make blend persistent

    // Apply intensity/blend map to display
    NvAPI_Status status = NvAPI_GPU_SetScanoutIntensity(
        displayId, 
        &intensityData, 
        &sticky
    );

    if (status != NVAPI_OK) {
        setError("Failed to apply blend map", status);
        return false;
    }

    // Update display status
    for (auto& display : m_displays) {
        if (display.displayId == displayId) {
            display.hasBlend = true;
            break;
        }
    }

    return true;
}

bool NVAPIWrapper::removeBlend(NvU32 displayId)
{
    if (!m_initialized) {
        setError("NVAPI not initialized");
        return false;
    }

    // To disable blend, set blendingTexture to NULL
    NV_SCANOUT_INTENSITY_DATA intensityData;
    memset(&intensityData, 0, sizeof(intensityData));
    intensityData.version = NV_SCANOUT_INTENSITY_DATA_VER;
    intensityData.width = 0;
    intensityData.height = 0;
    intensityData.blendingTexture = nullptr;
    intensityData.offsetTexture = nullptr;
    intensityData.offsetTexChannels = 0;

    int sticky = 0;

    NvAPI_Status status = NvAPI_GPU_SetScanoutIntensity(
        displayId, 
        &intensityData, 
        &sticky
    );

    if (status != NVAPI_OK) {
        setError("Failed to remove blend map", status);
        return false;
    }

    // Update display status
    for (auto& display : m_displays) {
        if (display.displayId == displayId) {
            display.hasBlend = false;
            break;
        }
    }

    return true;
}

///////////////////////////////////////////////////////////////////////////////
// 6. Combined Operations
///////////////////////////////////////////////////////////////////////////////

bool NVAPIWrapper::applyWarpAndBlend(NvU32 displayId, const MPCDIRegion& region)
{
    if (!m_initialized) {
        setError("NVAPI not initialized");
        return false;
    }

    // Apply warp first
    if (region.hasWarpMesh()) {
        if (!applyWarp(displayId, region)) {
            // Error already set by applyWarp()
            return false;
        }
    }

    // Then apply blend
    if (region.hasBlendMap()) {
        if (!applyBlend(displayId, region)) {
            // Blend failed - try to clean up warp
            if (region.hasWarpMesh()) {
                removeWarp(displayId);
            }
            // Error already set by applyBlend()
            return false;
        }
    }

    return true;
}

bool NVAPIWrapper::removeWarpAndBlend(NvU32 displayId)
{
    if (!m_initialized) {
        setError("NVAPI not initialized");
        return false;
    }

    bool warpSuccess = true;
    bool blendSuccess = true;

    // Remove warp
    if (!removeWarp(displayId)) {
        warpSuccess = false;
    }

    // Remove blend
    if (!removeBlend(displayId)) {
        blendSuccess = false;
    }

    if (!warpSuccess || !blendSuccess) {
        setError("Failed to completely remove warp and/or blend");
        return false;
    }

    return true;
}

///////////////////////////////////////////////////////////////////////////////
// 7. Status and Error Handling
///////////////////////////////////////////////////////////////////////////////

bool NVAPIWrapper::isWarpSupported() const
{
    if (!m_initialized || m_displays.empty()) {
        return false;
    }

    // Test warp support by attempting to query it with a NULL call
    // GeForce GPUs will return NVAPI_NOT_SUPPORTED
    // Quadro/RTX Professional GPUs will return NVAPI_OK or other valid status
    
    NV_SCANOUT_WARPING_DATA warpingData;
    memset(&warpingData, 0, sizeof(warpingData));
    warpingData.version = NV_SCANOUT_WARPING_VER;
    warpingData.numVertices = 0;
    warpingData.vertexFormat = NV_GPU_WARPING_VERTICE_FORMAT_TRIANGLES_XYUVRQ;
    warpingData.textureRect = nullptr;
    warpingData.vertices = nullptr;

    int maxNumVertices = 0;
    int sticky = 0;

    // Try to set empty warp on first display
    NvAPI_Status status = NvAPI_GPU_SetScanoutWarping(
        m_displays[0].displayId, 
        &warpingData, 
        &maxNumVertices, 
        &sticky
    );

    // NVAPI_NOT_SUPPORTED means feature not available (GeForce)
    // NVAPI_OK means feature is available (Quadro/RTX Pro)
    // Other errors might indicate temporary issues but feature exists
    return (status != NVAPI_NOT_SUPPORTED);
}

bool NVAPIWrapper::isBlendSupported() const
{
    if (!m_initialized || m_displays.empty()) {
        return false;
    }

    // Test blend support by attempting to query it with a NULL call
    NV_SCANOUT_INTENSITY_DATA intensityData;
    memset(&intensityData, 0, sizeof(intensityData));
    intensityData.version = NV_SCANOUT_INTENSITY_DATA_VER;
    intensityData.width = 0;
    intensityData.height = 0;
    intensityData.blendingTexture = nullptr;
    intensityData.offsetTexture = nullptr;
    intensityData.offsetTexChannels = 0;

    int sticky = 0;

    NvAPI_Status status = NvAPI_GPU_SetScanoutIntensity(
        m_displays[0].displayId, 
        &intensityData, 
        &sticky
    );

    return (status != NVAPI_NOT_SUPPORTED);
}

std::string NVAPIWrapper::getAPIVersion() const
{
    NvU32 version = 0;
    NvAPI_ShortString branch;
    
    NvAPI_Status status = NvAPI_SYS_GetDriverAndBranchVersion(&version, branch);
    if (status != NVAPI_OK) {
        return "Unknown";
    }

    std::ostringstream oss;
    oss << "Driver: " << (version / 100) << "." << (version % 100) 
        << " Branch: " << branch;
    return oss.str();
}

///////////////////////////////////////////////////////////////////////////////
// Internal Helper Methods
///////////////////////////////////////////////////////////////////////////////

void NVAPIWrapper::setError(const std::string& error)
{
    m_lastError = error;
}

void NVAPIWrapper::setError(const std::string& context, NvAPI_Status status)
{
    std::ostringstream oss;
    oss << context << ": " << getNVAPIErrorString(status);
    
    // Add helpful hints for common errors
    if (status == NVAPI_ACCESS_DENIED) {
        oss << "\n  HINT: This error typically means:";
        oss << "\n    1. Application needs to run with Administrator privileges";
        oss << "\n    2. Another application may be using warp/blend (try disabling other apps)";
        oss << "\n    3. Display is in exclusive fullscreen mode";
        oss << "\n    4. Windows Desktop Window Manager (DWM) may be interfering";
        oss << "\n  Try: Right-click application -> 'Run as Administrator'";
    }
    else if (status == NVAPI_NOT_SUPPORTED) {
        oss << "\n  HINT: Warp & Blend requires NVIDIA Quadro or RTX Professional GPU";
        oss << "\n        GeForce GPUs do NOT support this feature";
    }
    else if (status == NVAPI_INVALID_ARGUMENT) {
        oss << "\n  HINT: Check that mesh dimensions match display resolution";
    }
    
    m_lastError = oss.str();
}

std::string NVAPIWrapper::getNVAPIErrorString(NvAPI_Status status) const
{
    NvAPI_ShortString errorString;
    NvAPI_GetErrorMessage(status, errorString);
    return std::string(errorString);
}
