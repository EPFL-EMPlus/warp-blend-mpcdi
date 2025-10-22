#include "MPCDIParser.h"
#include <iostream>
#include <algorithm>

// TinyEXR for EXR loading (header only, implementation in main.cpp or separate file)
#define TINYEXR_USE_MINIZ 0
#define TINYEXR_USE_NANOZLIB 1

// Suppress warnings from external libraries
#pragma warning(push, 0)
#include "tinyexr.h"

// stb_image for PNG loading
#define STB_IMAGE_IMPLEMENTATION
#include "external/stb/stb_image.h"
#pragma warning(pop)

///////////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
///////////////////////////////////////////////////////////////////////////////

MPCDIParser::MPCDIParser() {
}

MPCDIParser::~MPCDIParser() {
}

///////////////////////////////////////////////////////////////////////////////
// Public Methods
///////////////////////////////////////////////////////////////////////////////

bool MPCDIParser::loadFiles(const std::string& exrPath, const std::string& pngPath, bool extractBlend) {
    clear();
    
    // Load warp mesh (required)
    if (!exrPath.empty()) {
        if (!loadWarpMesh(exrPath, extractBlend)) {
            return false;
        }
    }
    
    // Load blend map (optional)
    if (!pngPath.empty()) {
        if (!loadBlendMap(pngPath)) {
            return false;
        }
    }
    
    // Validate that we loaded something
    if (!m_data.isValid()) {
        setError("No valid data loaded - need at least warp mesh or blend map");
        return false;
    }
    
    return true;
}

bool MPCDIParser::loadWarpMesh(const std::string& exrPath, bool extractBlend) {
    std::cout << "Loading warp mesh from: " << exrPath << std::endl;
    
    MPCDIRegion& region = m_data.getPrimaryRegion();
    
    if (!loadEXRFile(exrPath, region, extractBlend)) {
        return false;
    }
    
    region.warpFile = exrPath;
    m_data.pfmPath = exrPath;  // Keep for compatibility, but it's actually EXR now
    
    std::cout << "  Warp mesh loaded: " << region.meshWidth << "x" << region.meshHeight 
              << " (" << region.getVertexCount() << " vertices)" << std::endl;
    
    return true;
}

bool MPCDIParser::loadBlendMap(const std::string& pngPath) {
    std::cout << "Loading blend map from: " << pngPath << std::endl;
    
    MPCDIRegion& region = m_data.getPrimaryRegion();
    
    if (!loadPNGFile(pngPath, region)) {
        return false;
    }
    
    region.blendFile = pngPath;
    m_data.pngPath = pngPath;
    
    std::cout << "  Blend map loaded: " << region.blendWidth << "x" << region.blendHeight 
              << " (" << region.blendChannels << " channels)" << std::endl;
    
    return true;
}

void MPCDIParser::clear() {
    m_data.clear();
    m_error.clear();
}

///////////////////////////////////////////////////////////////////////////////
// Private Methods - EXR Loading
///////////////////////////////////////////////////////////////////////////////

bool MPCDIParser::loadEXRFile(const std::string& path, MPCDIRegion& region, bool extractBlend) {
    float* rgba = nullptr;
    int width, height;
    const char* err = nullptr;
    
    // Load EXR image
    int ret = LoadEXR(&rgba, &width, &height, path.c_str(), &err);
    
    if (ret != TINYEXR_SUCCESS) {
        if (err) {
            setError("Failed to load EXR file: " + path + " - " + std::string(err));
            FreeEXRErrorMessage(err);
        } else {
            setError("Failed to load EXR file: " + path);
        }
        return false;
    }
    
    if (width <= 0 || height <= 0) {
        setError("Invalid EXR dimensions: " + std::to_string(width) + "x" + std::to_string(height));
        free(rgba);
        return false;
    }
    
    // Convert RGBA interleaved to RGB (3 channels)
    // TinyEXR LoadEXR returns RGBA float data
    int pixelCount = width * height;
    int floatCount = pixelCount * 3;  // RGB only
    
    region.warpMesh.resize(static_cast<size_t>(floatCount));
    for (int i = 0; i < pixelCount; i++) {
        region.warpMesh[static_cast<size_t>(i) * 3 + 0] = rgba[i * 4 + 0];  // R = U coordinate
        region.warpMesh[static_cast<size_t>(i) * 3 + 1] = rgba[i * 4 + 1];  // G = V coordinate
        region.warpMesh[static_cast<size_t>(i) * 3 + 2] = rgba[i * 4 + 2];  // B (for future use)
    }
    
    // Extract blue channel as blend data if requested
    if (extractBlend) {
        // Convert blue channel (float 0-1) to uint8 (0-255) blend map
        region.blendMap.resize(static_cast<size_t>(pixelCount));
        for (int i = 0; i < pixelCount; i++) {
            float blendValue = rgba[i * 4 + 2];  // Blue channel
            // Clamp to [0, 1] and convert to uint8
            blendValue = (blendValue < 0.0f) ? 0.0f : (blendValue > 1.0f) ? 1.0f : blendValue;
            region.blendMap[static_cast<size_t>(i)] = static_cast<uint8_t>(blendValue * 255.0f);
        }
        region.blendWidth = width;
        region.blendHeight = height;
        region.blendChannels = 1;  // Single channel (grayscale alpha)
        
        std::cout << "  Blend data extracted from blue channel" << std::endl;
    }
    
    // Free TinyEXR allocated memory
    free(rgba);
    
    // Store dimensions
    region.meshWidth = width;
    region.meshHeight = height;
    region.width = width;
    region.height = height;
    
    std::cout << "  EXR format: RGB, " << width << "x" << height << std::endl;
    
    return true;
}

///////////////////////////////////////////////////////////////////////////////
// Private Methods - PNG Loading
///////////////////////////////////////////////////////////////////////////////

bool MPCDIParser::loadPNGFile(const std::string& path, MPCDIRegion& region) {
    int width, height, channels;
    
    // Load PNG using stb_image
    // Force 4 channels (RGBA) for consistency
    unsigned char* data = stbi_load(path.c_str(), &width, &height, &channels, 0);
    
    if (!data) {
        setError("Failed to load PNG file: " + path + " - " + std::string(stbi_failure_reason()));
        return false;
    }
    
    if (width <= 0 || height <= 0) {
        setError("Invalid PNG dimensions: " + std::to_string(width) + "x" + std::to_string(height));
        stbi_image_free(data);
        return false;
    }
    
    // Copy data to region
    size_t dataSize = static_cast<size_t>(width) * static_cast<size_t>(height) * static_cast<size_t>(channels);
    region.blendMap.resize(dataSize);
    std::copy(data, data + dataSize, region.blendMap.begin());
    
    // Store dimensions
    region.blendWidth = width;
    region.blendHeight = height;
    region.blendChannels = channels;
    
    // Update region dimensions if not set by warp mesh
    if (region.width == 0) region.width = width;
    if (region.height == 0) region.height = height;
    
    // Free stb_image data
    stbi_image_free(data);
    
    std::cout << "  PNG format: " << channels << " channels";
    if (channels == 4) {
        std::cout << " (RGBA - alpha channel available)";
    } else if (channels == 3) {
        std::cout << " (RGB - no alpha channel)";
    }
    std::cout << std::endl;
    
    return true;
}

///////////////////////////////////////////////////////////////////////////////
// Error Handling
///////////////////////////////////////////////////////////////////////////////

void MPCDIParser::setError(const std::string& error) {
    m_error = error;
    std::cerr << "MPCDIParser Error: " << error << std::endl;
}
