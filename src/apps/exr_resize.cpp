// exr_resize.cpp - Resize EXR files while preserving 32-bit float precision
// Simple standalone tool using TinyEXR

#define TINYEXR_USE_MINIZ 0
#define TINYEXR_USE_NANOZLIB 1
#define TINYEXR_IMPLEMENTATION

// Suppress warnings from external library
#pragma warning(push, 0)
#include "tinyexr.h"
#pragma warning(pop)

#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "Usage: " << argv[0] << " <input.exr> <output.exr> <percent>" << std::endl;
        std::cerr << "Example: " << argv[0] << " input.exr output_50.exr 50" << std::endl;
        return 1;
    }

    const char* inputPath = argv[1];
    const char* outputPath = argv[2];
    float percent = static_cast<float>(std::atof(argv[3]));

    if (percent <= 0.0f || percent > 100.0f) {
        std::cerr << "ERROR: Percent must be between 0 and 100" << std::endl;
        return 1;
    }

    std::cout << "========================================" << std::endl;
    std::cout << "EXR Resize Utility" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "Input:  " << inputPath << std::endl;
    std::cout << "Output: " << outputPath << std::endl;
    std::cout << "Scale:  " << percent << "%" << std::endl;
    std::cout << std::endl;

    // Load EXR
    float* rgba = nullptr;
    int width, height;
    const char* err = nullptr;

    int ret = LoadEXR(&rgba, &width, &height, inputPath, &err);
    if (ret != TINYEXR_SUCCESS) {
        std::cerr << "ERROR loading EXR: " << (err ? err : "unknown error") << std::endl;
        if (err) FreeEXRErrorMessage(err);
        return 1;
    }

    std::cout << "Loaded: " << width << "x" << height << std::endl;

    // Calculate new size
    float scale = percent / 100.0f;
    int newWidth = (std::max)(1, static_cast<int>(std::round(static_cast<float>(width) * scale)));
    int newHeight = (std::max)(1, static_cast<int>(std::round(static_cast<float>(height) * scale)));

    std::cout << "Output: " << newWidth << "x" << newHeight << std::endl;
    std::cout << std::endl;
    std::cout << "Resizing (NaN-aware bilinear filtering)..." << std::endl;

    // Resize - LoadEXR returns interleaved RGBA format
    std::vector<float> rChannel(static_cast<size_t>(newWidth) * static_cast<size_t>(newHeight));
    std::vector<float> gChannel(static_cast<size_t>(newWidth) * static_cast<size_t>(newHeight));
    std::vector<float> bChannel(static_cast<size_t>(newWidth) * static_cast<size_t>(newHeight));

    // Helper lambda to check if a float is NaN
    auto isNaN = [](float f) { return std::isnan(f); };

    for (int y = 0; y < newHeight; ++y) {
        if (y % 100 == 0 && y > 0) {
            std::cout << "  " << (y * 100 / newHeight) << "%..." << std::endl;
        }

        for (int x = 0; x < newWidth; ++x) {
            // Map output pixel to source space
            float srcX = (static_cast<float>(x) + 0.5f) / static_cast<float>(newWidth) * static_cast<float>(width) - 0.5f;
            float srcY = (static_cast<float>(y) + 0.5f) / static_cast<float>(newHeight) * static_cast<float>(height) - 0.5f;

            // Get integer and fractional parts for bilinear interpolation
            int x0 = static_cast<int>(std::floor(srcX));
            int y0 = static_cast<int>(std::floor(srcY));
            int x1 = x0 + 1;
            int y1 = y0 + 1;

            float fx = srcX - std::floor(srcX);
            float fy = srcY - std::floor(srcY);

            // Sample 4 neighboring pixels
            auto samplePixel = [&](int px, int py, int channel) -> float {
                if (px < 0 || px >= width || py < 0 || py >= height) {
                    return std::numeric_limits<float>::quiet_NaN();
                }
                int idx = (py * width + px) * 4 + channel;
                return rgba[idx];
            };

            // For each channel, collect valid (non-NaN) samples and average them
            auto resampleChannel = [&](int channel) -> float {
                float f00 = samplePixel(x0, y0, channel);
                float f10 = samplePixel(x1, y0, channel);
                float f01 = samplePixel(x0, y1, channel);
                float f11 = samplePixel(x1, y1, channel);

                // Collect weights and values for valid pixels
                float sum = 0.0f;
                float totalWeight = 0.0f;

                // Bilinear weights
                float w00 = (1.0f - fx) * (1.0f - fy);
                float w10 = fx * (1.0f - fy);
                float w01 = (1.0f - fx) * fy;
                float w11 = fx * fy;

                if (!isNaN(f00)) {
                    sum += f00 * w00;
                    totalWeight += w00;
                }
                if (!isNaN(f10)) {
                    sum += f10 * w10;
                    totalWeight += w10;
                }
                if (!isNaN(f01)) {
                    sum += f01 * w01;
                    totalWeight += w01;
                }
                if (!isNaN(f11)) {
                    sum += f11 * w11;
                    totalWeight += w11;
                }

                // If no valid pixels, return NaN
                if (totalWeight == 0.0f) {
                    return std::numeric_limits<float>::quiet_NaN();
                }

                // Normalize by total weight
                return sum / totalWeight;
            };

            size_t outIdx = static_cast<size_t>(y) * static_cast<size_t>(newWidth) + static_cast<size_t>(x);
            rChannel[outIdx] = resampleChannel(0);  // R
            gChannel[outIdx] = resampleChannel(1);  // G
            bChannel[outIdx] = resampleChannel(2);  // B
        }
    }

    free(rgba);

    std::cout << "  100%" << std::endl;
    std::cout << std::endl;
    std::cout << "Saving EXR..." << std::endl;

    // Prepare EXR for saving
    EXRHeader header;
    InitEXRHeader(&header);

    EXRImage image;
    InitEXRImage(&image);

    image.num_channels = 3;

    float* image_ptr[3];
    image_ptr[0] = &bChannel[0];  // B
    image_ptr[1] = &gChannel[0];  // G
    image_ptr[2] = &rChannel[0];  // R

    image.images = (unsigned char**)image_ptr;
    image.width = newWidth;
    image.height = newHeight;

    header.num_channels = 3;
    header.channels = (EXRChannelInfo*)malloc(sizeof(EXRChannelInfo) * 3);
    
    // Use strncpy_s for safer string copying
    strncpy_s(header.channels[0].name, sizeof(header.channels[0].name), "B", _TRUNCATE);
    strncpy_s(header.channels[1].name, sizeof(header.channels[1].name), "G", _TRUNCATE);
    strncpy_s(header.channels[2].name, sizeof(header.channels[2].name), "R", _TRUNCATE);

    header.pixel_types = (int*)malloc(sizeof(int) * 3);
    header.requested_pixel_types = (int*)malloc(sizeof(int) * 3);
    for (int i = 0; i < 3; i++) {
        header.pixel_types[i] = TINYEXR_PIXELTYPE_FLOAT;
        header.requested_pixel_types[i] = TINYEXR_PIXELTYPE_FLOAT;
    }

    // Use no compression to avoid zlib dependency
    header.compression_type = TINYEXR_COMPRESSIONTYPE_NONE;

    ret = SaveEXRImageToFile(&image, &header, outputPath, &err);
    
    free(header.channels);
    free(header.pixel_types);
    free(header.requested_pixel_types);

    if (ret != TINYEXR_SUCCESS) {
        std::cerr << "ERROR saving EXR: " << (err ? err : "unknown error") << std::endl;
        if (err) FreeEXRErrorMessage(err);
        return 1;
    }

    std::cout << "✓ Saved: " << outputPath << std::endl;
    std::cout << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "Complete!" << std::endl;
    std::cout << "========================================" << std::endl;

    return 0;
}
