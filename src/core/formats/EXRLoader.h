// EXRLoader.h - Minimal EXR header parser for warp/blend data
// Uses TinyEXR to load EXR files
#pragma once

#include <string>
#include <vector>
#include <stdexcept>

// TinyEXR for loading EXR files
#define TINYEXR_USE_MINIZ 0
#define TINYEXR_USE_NANOZLIB 1
#define TINYEXR_IMPLEMENTATION
#include "external/tinyexr/tinyexr.h"

class EXRLoader {
public:
    struct WarpBlendData {
        int width;
        int height;
        std::vector<float> data;  // Interleaved: U, V, Alpha per pixel (width*height*3 floats)
    };

    // Load EXR file containing warp/blend data
    // Format:
    // - Resolution: can be any size (will be scaled to match desktop)
    // - R channel: U texture coordinate [0,1] (left to right)
    // - G channel: V texture coordinate [0,1] (bottom to top)  
    // - B channel: Alpha/blend value [0,1]
    static WarpBlendData loadEXR(const std::string& filename) {
        WarpBlendData result;
        
        int width, height;
        float* rgba = nullptr;
        const char* err = nullptr;
        
        // LoadEXR returns interleaved RGBA format
        int ret = LoadEXR(&rgba, &width, &height, filename.c_str(), &err);
        
        if (ret != TINYEXR_SUCCESS) {
            std::string errorMsg = "Failed to load EXR file: " + filename;
            if (err) {
                errorMsg += "\nTinyEXR Error: " + std::string(err);
                FreeEXRErrorMessage(err);
            }
            throw std::runtime_error(errorMsg);
        }
        
        result.width = width;
        result.height = height;
        
        int pixelCount = width * height;
        result.data.reserve(static_cast<size_t>(pixelCount) * 3);
        
        // Extract RGB channels from interleaved RGBA (R=U, G=V, B=Alpha)
        // LoadEXR returns: [R0,G0,B0,A0, R1,G1,B1,A1, ...]
        for (int i = 0; i < pixelCount; ++i) {
            int idx = i * 4;  // RGBA format
            result.data.push_back(rgba[idx + 0]);  // R = U coordinate
            result.data.push_back(rgba[idx + 1]);  // G = V coordinate
            result.data.push_back(rgba[idx + 2]);  // B = Alpha/blend
        }
        
        free(rgba);
        
        return result;
    }
};
