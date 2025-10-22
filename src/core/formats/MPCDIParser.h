#pragma once

#include "MPCDIData.h"
#include <string>

///////////////////////////////////////////////////////////////////////////////
// MPCDIParser.h
// 
// Parser for loading warp mesh (EXR) and blend map (PNG) files
// EXR-only workflow - use pfm-to-exr tool to convert legacy PFM files
///////////////////////////////////////////////////////////////////////////////

/// <summary>
/// Parser for loading EXR warp mesh and PNG blend map files directly
/// </summary>
class MPCDIParser {
public:
    MPCDIParser();
    ~MPCDIParser();
    
    /// <summary>
    /// Load warp mesh and blend map from EXR and PNG files
    /// </summary>
    /// <param name="exrPath">Path to EXR warp mesh file</param>
    /// <param name="pngPath">Path to PNG blend map file (can be empty)</param>
    /// <param name="extractBlend">If true, extract blue channel from EXR as blend data</param>
    /// <returns>True if files loaded successfully</returns>
    bool loadFiles(const std::string& exrPath, const std::string& pngPath = "", bool extractBlend = false);
    
    /// <summary>
    /// Load only warp mesh from EXR file
    /// </summary>
    /// <param name="exrPath">Path to EXR warp mesh file</param>
    /// <param name="extractBlend">If true, extract blue channel from EXR as blend data</param>
    /// <returns>True if loaded successfully</returns>
    bool loadWarpMesh(const std::string& exrPath, bool extractBlend = false);
    
    /// <summary>
    /// Load only blend map from PNG file
    /// </summary>
    /// <param name="pngPath">Path to PNG blend map file</param>
    /// <returns>True if loaded successfully</returns>
    bool loadBlendMap(const std::string& pngPath);
    
    /// <summary>
    /// Get the parsed data
    /// </summary>
    /// <returns>Reference to MPCDIData structure</returns>
    const MPCDIData& getData() const { return m_data; }
    
    /// <summary>
    /// Get last error message
    /// </summary>
    /// <returns>Error message string</returns>
    const std::string& getError() const { return m_error; }
    
    /// <summary>
    /// Clear all loaded data
    /// </summary>
    void clear();

private:
    /// <summary>
    /// Load EXR (OpenEXR) file
    /// </summary>
    /// <param name="path">File path</param>
    /// <param name="region">Region to store data in</param>
    /// <param name="extractBlend">If true, extract blue channel as blend data</param>
    /// <returns>True if loaded successfully</returns>
    bool loadEXRFile(const std::string& path, MPCDIRegion& region, bool extractBlend);
    
    /// <summary>
    /// Load PNG file using stb_image
    /// </summary>
    /// <param name="path">File path</param>
    /// <param name="region">Region to store data in</param>
    /// <returns>True if loaded successfully</returns>
    bool loadPNGFile(const std::string& path, MPCDIRegion& region);
    
    /// <summary>
    /// Set error message
    /// </summary>
    void setError(const std::string& error);

private:
    MPCDIData m_data;       // Parsed data
    std::string m_error;    // Last error message
};
