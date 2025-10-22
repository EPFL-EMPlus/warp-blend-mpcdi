#pragma once

#include <string>
#include <vector>
#include <cstdint>

///////////////////////////////////////////////////////////////////////////////
// MPCDIData.h
// 
// Data structures for storing warp mesh and blend map data
// Simplified version - loads PFM warp mesh and PNG blend map directly
// (No XML parsing, no ZIP extraction needed)
///////////////////////////////////////////////////////////////////////////////

/// <summary>
/// Represents a single display region with warp mesh and blend map
/// </summary>
struct MPCDIRegion {
    std::string id;                         // Region identifier (e.g., "region0")
    
    // Display dimensions
    int x;                                  // Region X position (usually 0)
    int y;                                  // Region Y position (usually 0)
    int width;                              // Region width in pixels
    int height;                             // Region height in pixels
    
    // Warp mesh data (from PFM file)
    std::vector<float> warpMesh;            // Warp mesh vertex data
    int meshWidth;                          // Warp mesh grid width
    int meshHeight;                         // Warp mesh grid height
    
    // Blend map data (from PNG file)
    std::vector<uint8_t> blendMap;          // Blend map pixel data (RGBA)
    int blendWidth;                         // Blend map width in pixels
    int blendHeight;                        // Blend map height in pixels
    int blendChannels;                      // Number of channels (3=RGB, 4=RGBA)
    
    // File paths (for reference)
    std::string warpFile;                   // Path to PFM warp mesh file
    std::string blendFile;                  // Path to PNG blend map file
    
    /// <summary>
    /// Constructor - initializes to default values
    /// </summary>
    MPCDIRegion()
        : id("region0")
        , x(0)
        , y(0)
        , width(0)
        , height(0)
        , meshWidth(0)
        , meshHeight(0)
        , blendWidth(0)
        , blendHeight(0)
        , blendChannels(0)
    {
    }
    
    /// <summary>
    /// Check if warp mesh is loaded
    /// </summary>
    bool hasWarpMesh() const {
        return !warpMesh.empty() && meshWidth > 0 && meshHeight > 0;
    }
    
    /// <summary>
    /// Check if blend map is loaded
    /// </summary>
    bool hasBlendMap() const {
        return !blendMap.empty() && blendWidth > 0 && blendHeight > 0;
    }
    
    /// <summary>
    /// Get total number of vertices in warp mesh
    /// </summary>
    int getVertexCount() const {
        return meshWidth * meshHeight;
    }
    
    /// <summary>
    /// Get total number of pixels in blend map
    /// </summary>
    int getBlendPixelCount() const {
        return blendWidth * blendHeight;
    }
};

/// <summary>
/// Container for all warp and blend data
/// Simplified version - no MPCDI metadata (version, profile, etc.)
/// Just the essential data needed for NVAPI
/// </summary>
struct MPCDIData {
    std::vector<MPCDIRegion> regions;       // Display regions (typically one)
    
    // Optional: store source file paths for debugging/logging
    std::string pfmPath;                    // Path to loaded PFM file
    std::string pngPath;                    // Path to loaded PNG file
    
    /// <summary>
    /// Constructor
    /// </summary>
    MPCDIData() {
        // Start with one default region
        regions.resize(1);
    }
    
    /// <summary>
    /// Check if any data is loaded
    /// </summary>
    bool isValid() const {
        if (regions.empty()) return false;
        
        // At least one region should have warp mesh OR blend map
        for (const auto& region : regions) {
            if (region.hasWarpMesh() || region.hasBlendMap()) {
                return true;
            }
        }
        return false;
    }
    
    /// <summary>
    /// Get the primary region (index 0)
    /// </summary>
    MPCDIRegion& getPrimaryRegion() {
        if (regions.empty()) {
            regions.resize(1);
        }
        return regions[0];
    }
    
    /// <summary>
    /// Get the primary region (const version)
    /// </summary>
    const MPCDIRegion& getPrimaryRegion() const {
        static MPCDIRegion empty;
        if (regions.empty()) return empty;
        return regions[0];
    }
    
    /// <summary>
    /// Clear all data
    /// </summary>
    void clear() {
        regions.clear();
        pfmPath.clear();
        pngPath.clear();
    }
};

///////////////////////////////////////////////////////////////////////////////
// PFM Format Notes
///////////////////////////////////////////////////////////////////////////////
//
// PFM (Portable Float Map) is a simple format for storing floating-point data.
// 
// Header format:
//   PF\n              (for RGB)  or  Pf\n  (for grayscale)
//   <width> <height>\n
//   <scale>\n        (negative for little-endian, positive for big-endian)
//
// Data:
//   Binary float array (width * height * channels)
//   Bottom-to-top scanline order (flip vertically when reading)
//
// For warp mesh:
//   - Typically stores (x, y) displacement values per vertex
//   - Can be RGB (3 channels) or grayscale (1 channel)
//   - Grid dimensions define mesh resolution
//
///////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////
// PNG Format Notes
///////////////////////////////////////////////////////////////////////////////
//
// PNG blend maps are standard PNG images, typically with alpha channel.
//
// For edge blending:
//   - Alpha channel defines blend intensity
//   - 0 = fully transparent (no contribution)
//   - 255 = fully opaque (full contribution)
//   - Can also use RGB values directly if no alpha
//
// NVAPI expects:
//   - Float array with RGB values (0.0 - 1.0)
//   - Will need conversion: uint8 -> float (divide by 255.0)
//
///////////////////////////////////////////////////////////////////////////////
