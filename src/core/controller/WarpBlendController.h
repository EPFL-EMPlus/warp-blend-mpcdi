///////////////////////////////////////////////////////////////////////////////
// WarpBlendController.h
// 
// High-level controller for MPCDI warp & blend operations
// Manages the complete workflow: load files, apply to display, persist settings
///////////////////////////////////////////////////////////////////////////////

#pragma once

#include "MPCDIParser.h"
#include "MPCDIData.h"
#include "NVAPIWrapper.h"
#include <string>
#include <memory>

///////////////////////////////////////////////////////////////////////////////
// WarpBlendController Class
///////////////////////////////////////////////////////////////////////////////

class WarpBlendController {
public:
    WarpBlendController();
    ~WarpBlendController();

    ///////////////////////////////////////////////////////////////////////////
    // Initialization
    ///////////////////////////////////////////////////////////////////////////
    
    /// Initialize the controller (NVAPI, display enumeration)
    bool initialize();
    
    /// Check if controller is initialized
    bool isInitialized() const { return m_initialized; }

    ///////////////////////////////////////////////////////////////////////////
    // File Loading
    ///////////////////////////////////////////////////////////////////////////
    
    /// Load warp mesh (EXR) and blend map (PNG) files
    /// @param exrPath Path to EXR warp mesh file
    /// @param pngPath Path to PNG blend map file
    /// @param extractBlend If true, extract blue channel from EXR as blend data
    /// @return true on success, false on failure
    bool loadWarpBlendFiles(const std::string& exrPath, const std::string& pngPath, bool extractBlend = false);

    ///////////////////////////////////////////////////////////////////////////
    // Enable/Disable
    ///////////////////////////////////////////////////////////////////////////
    
    /// Enable warp & blend with currently loaded files
    /// Must call loadWarpBlendFiles() first
    /// @return true on success, false on failure
    bool enable();
    
    /// Disable warp & blend (remove from display)
    /// @return true on success, false on failure
    bool disable();
    
    /// Disable warp & blend on a specific display
    /// @param displayId The display to remove warp/blend from
    /// @return true on success, false on failure
    bool disableDisplay(NvU32 displayId);
    
    /// Check if warp & blend is currently enabled
    bool isEnabled() const;

    ///////////////////////////////////////////////////////////////////////////
    // Access
    ///////////////////////////////////////////////////////////////////////////
    
    /// Get error message from last operation
    std::string getError() const { return m_lastError; }
    
    /// Get loaded MPCDI data
    const MPCDIData* getData() const;
    
    /// Get NVAPI wrapper (for display queries)
    const NVAPIWrapper* getNVAPI() const { return m_nvapi.get(); }
    
    /// Get NVAPI wrapper (non-const for operations)
    NVAPIWrapper* getNVAPI() { return m_nvapi.get(); }

private:
    ///////////////////////////////////////////////////////////////////////////
    // Internal Helpers
    ///////////////////////////////////////////////////////////////////////////
    
    void setError(const std::string& error);
    NvU32 getPrimaryDisplayId() const;

    ///////////////////////////////////////////////////////////////////////////
    // Member Variables
    ///////////////////////////////////////////////////////////////////////////
    
    std::unique_ptr<MPCDIParser> m_parser;
    std::unique_ptr<NVAPIWrapper> m_nvapi;
    std::string m_lastError;
    bool m_initialized;
    bool m_filesLoaded;
};