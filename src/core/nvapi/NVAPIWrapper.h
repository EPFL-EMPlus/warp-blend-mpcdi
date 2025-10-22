///////////////////////////////////////////////////////////////////////////////
// NVAPIWrapper.h
// 
// Wrapper for NVIDIA NVAPI warp and blend functionality
// Provides high-level interface to NVIDIA's scanout warping and intensity APIs
///////////////////////////////////////////////////////////////////////////////

#pragma once

#include "MPCDIData.h"

// Suppress warnings from external library
#pragma warning(push, 0)
#include "external/nvapi/nvapi.h"
#pragma warning(pop)

#include <string>
#include <vector>
#include <memory>

///////////////////////////////////////////////////////////////////////////////
// Display Information Structure
///////////////////////////////////////////////////////////////////////////////

struct DisplayInfo {
    NvU32 displayId;                  // NVAPI display identifier
    NvPhysicalGpuHandle gpuHandle;    // GPU this display is connected to
    std::string displayName;          // Win32 display name (e.g., "\\\\.\\DISPLAY1")
    bool isActive;                    // Is display currently active
    
    // Display rectangles (4 coordinate systems)
    NvSBox desktopRect;               // Windows desktop coordinates
    NvSBox scanoutRect;               // GPU scanout coordinates
    NvSBox viewportRect;              // Viewport rectangle (subset of scanout)
    NvSBox osRect;                    // OS/Win32 coordinates
    
    // Current warp/blend status
    bool hasWarp;                     // Is warp currently applied
    bool hasBlend;                    // Is blend currently applied
    
    DisplayInfo() 
        : displayId(0)
        , gpuHandle(nullptr)
        , isActive(false)
        , hasWarp(false)
        , hasBlend(false)
    {
        memset(&desktopRect, 0, sizeof(desktopRect));
        memset(&scanoutRect, 0, sizeof(scanoutRect));
        memset(&viewportRect, 0, sizeof(viewportRect));
        memset(&osRect, 0, sizeof(osRect));
    }
};

///////////////////////////////////////////////////////////////////////////////
// NVAPIWrapper Class
///////////////////////////////////////////////////////////////////////////////

class NVAPIWrapper {
public:
    NVAPIWrapper();
    ~NVAPIWrapper();

    // Disable copy/move
    NVAPIWrapper(const NVAPIWrapper&) = delete;
    NVAPIWrapper& operator=(const NVAPIWrapper&) = delete;

    ///////////////////////////////////////////////////////////////////////////
    // 1. Initialization
    ///////////////////////////////////////////////////////////////////////////
    
    /// Initialize NVAPI library
    /// Must be called before any other NVAPI operations
    /// @return true on success, false on failure
    bool initialize();
    
    /// Shutdown NVAPI library
    /// Cleans up all resources and disables any active warp/blend
    void shutdown();
    
    /// Check if NVAPI is initialized
    bool isInitialized() const { return m_initialized; }

    ///////////////////////////////////////////////////////////////////////////
    // 2. GPU and Display Enumeration
    ///////////////////////////////////////////////////////////////////////////
    
    /// Enumerate all NVIDIA GPUs in the system
    /// @return Number of GPUs found
    int enumerateGPUs();
    
    /// Get number of enumerated GPUs
    int getGPUCount() const { return static_cast<int>(m_gpuHandles.size()); }
    
    /// Enumerate all displays connected to all GPUs
    /// Must call enumerateGPUs() first
    /// @return Number of active displays found
    int enumerateDisplays();
    
    /// Get list of all enumerated displays
    const std::vector<DisplayInfo>& getDisplays() const { return m_displays; }
    
    /// Get display by index
    const DisplayInfo* getDisplay(int index) const;
    
    /// Get display by display ID
    const DisplayInfo* getDisplayById(NvU32 displayId) const;

    ///////////////////////////////////////////////////////////////////////////
    // 3. Display Configuration Query
    ///////////////////////////////////////////////////////////////////////////
    
    /// Query display configuration (rectangles, resolution, etc.)
    /// @param displayId The NVAPI display identifier
    /// @param outInfo Receives display configuration information
    /// @return true on success, false on failure
    bool queryDisplayConfiguration(NvU32 displayId, DisplayInfo& outInfo);
    
    /// Update all display configurations
    /// Refreshes rectangle information for all enumerated displays
    /// @return Number of displays successfully updated
    int updateDisplayConfigurations();

    ///////////////////////////////////////////////////////////////////////////
    // 4. Warp Application
    ///////////////////////////////////////////////////////////////////////////
    
    /// Apply warp mesh to a display (from MPCDI PFM with 3D unprojection)
    /// @param displayId The NVAPI display identifier
    /// @param region MPCDI region containing warp mesh data
    /// @return true on success, false on failure
    bool applyWarp(NvU32 displayId, const MPCDIRegion& region);
    
    /// Apply warp from direct UV coordinates (from EXR or other pre-calculated source)
    /// @param displayId The NVAPI display identifier
    /// @param width Width of UV map (can be different from display resolution)
    /// @param height Height of UV map (can be different from display resolution)
    /// @param uvData Interleaved UV coordinates: [u0,v0,u1,v1,...] in normalized [0,1] space
    /// @param alphaData Optional alpha/blend data (can be nullptr for warp-only)
    /// @return true on success, false on failure
    /// 
    /// Notes:
    /// - If uvMap resolution < display resolution: warp is upscaled, display is cropped/centered
    /// - If uvMap resolution > display resolution: warp is downscaled to fit
    /// - UV coordinates are in normalized [0,1] space (will be scaled to desktop dimensions)
    bool applyWarpFromUV(NvU32 displayId, int width, int height,
                        const float* uvData, const float* alphaData = nullptr);
    
    /// Remove warp from a display
    /// @param displayId The NVAPI display identifier
    /// @return true on success, false on failure
    bool removeWarp(NvU32 displayId);

    ///////////////////////////////////////////////////////////////////////////
    // 5. Blend Application (STUB - to be implemented)
    ///////////////////////////////////////////////////////////////////////////
    
    /// Apply blend map to a display
    /// @param displayId The NVAPI display identifier
    /// @param region MPCDI region containing blend map data
    /// @return true on success, false on failure
    bool applyBlend(NvU32 displayId, const MPCDIRegion& region);
    
    /// Remove blend from a display
    /// @param displayId The NVAPI display identifier
    /// @return true on success, false on failure
    bool removeBlend(NvU32 displayId);

    ///////////////////////////////////////////////////////////////////////////
    // 6. Combined Operations
    ///////////////////////////////////////////////////////////////////////////
    
    /// Apply both warp and blend to a display
    /// @param displayId The NVAPI display identifier
    /// @param region MPCDI region containing warp mesh and blend map
    /// @return true on success, false on failure
    bool applyWarpAndBlend(NvU32 displayId, const MPCDIRegion& region);
    
    /// Remove both warp and blend from a display
    /// @param displayId The NVAPI display identifier
    /// @return true on success, false on failure
    bool removeWarpAndBlend(NvU32 displayId);

    ///////////////////////////////////////////////////////////////////////////
    // 7. Status and Error Handling
    ///////////////////////////////////////////////////////////////////////////
    
    /// Get last error message
    std::string getError() const { return m_lastError; }
    
    /// Check if warp is supported on this system
    bool isWarpSupported() const;
    
    /// Check if blend is supported on this system
    bool isBlendSupported() const;
    
    /// Get NVAPI version string
    std::string getAPIVersion() const;

    ///////////////////////////////////////////////////////////////////////////
    // 8. Debug Options
    ///////////////////////////////////////////////////////////////////////////
    
    /// Enable/disable OBJ file export for warp mesh debugging
    /// @param enable true to export OBJ files, false to disable
    void setExportOBJ(bool enable) { m_exportOBJ = enable; }
    
    /// Check if OBJ export is enabled
    bool isExportOBJEnabled() const { return m_exportOBJ; }

private:
    ///////////////////////////////////////////////////////////////////////////
    // Internal Helper Methods
    ///////////////////////////////////////////////////////////////////////////
    
    /// Set last error message
    void setError(const std::string& error);
    
    /// Set error from NVAPI status
    void setError(const std::string& context, NvAPI_Status status);
    
    /// Get NVAPI error string
    std::string getNVAPIErrorString(NvAPI_Status status) const;
    
    /// Query scanout configuration for a display
    bool queryScanoutConfiguration(NvU32 displayId, DisplayInfo& info);
    
    /// Query OS coordinates for a display
    bool queryOSCoordinates(NvU32 displayId, DisplayInfo& info);

    ///////////////////////////////////////////////////////////////////////////
    // Member Variables
    ///////////////////////////////////////////////////////////////////////////
    
    bool m_initialized;                              // Is NVAPI initialized?
    std::string m_lastError;                         // Last error message
    bool m_exportOBJ;                                // Export OBJ files for debugging?
    
    // GPU and display data
    std::vector<NvPhysicalGpuHandle> m_gpuHandles;   // Handles to all GPUs
    std::vector<DisplayInfo> m_displays;             // All enumerated displays
    
    // Persistent warp/blend data (must stay alive while warp is active)
    std::vector<float> m_warpVertices;               // Warp mesh vertices (kept alive)
    std::vector<uint8_t> m_blendData;                // Blend map data (kept alive)
};
