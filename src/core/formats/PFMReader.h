#pragma once

#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <cstring>
#include <algorithm>

// PFM (Portable Float Map) Reader
// Format: ASCII header followed by binary float data
// Header:
//   Line 1: "PF" (RGB) or "Pf" (grayscale)
//   Line 2: width height
//   Line 3: scale (negative = little-endian, positive = big-endian)
// Data: Binary float values, stored bottom-to-top (flip needed)

struct PFMData {
    std::vector<float> data;  // Flattened: [RGB RGB RGB...] or [Y Y Y...]
    int width;
    int height;
    int channels;             // 3 for RGB, 1 for grayscale
    bool valid;
    std::string error;
};

class PFMReader {
public:
    static PFMData read(const std::string& filename) {
        PFMData result = {};
        result.valid = false;

        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            result.error = "Failed to open file: " + filename;
            return result;
        }

        // Read header line 1: identifier
        std::string identifier;
        std::getline(file, identifier);
        identifier.erase(std::remove(identifier.begin(), identifier.end(), '\r'), identifier.end());
        identifier.erase(std::remove(identifier.begin(), identifier.end(), '\n'), identifier.end());

        if (identifier != "PF" && identifier != "Pf") {
            result.error = "Invalid PFM identifier: " + identifier;
            return result;
        }

        result.channels = (identifier == "PF") ? 3 : 1;

        // Read header line 2: dimensions
        std::string dimensions;
        std::getline(file, dimensions);
        std::istringstream dim_stream(dimensions);
        if (!(dim_stream >> result.width >> result.height)) {
            result.error = "Failed to parse dimensions";
            return result;
        }

        // Read header line 3: scale
        std::string scale_line;
        std::getline(file, scale_line);
        float scale;
        std::istringstream scale_stream(scale_line);
        if (!(scale_stream >> scale)) {
            result.error = "Failed to parse scale";
            return result;
        }

        bool little_endian = (scale < 0);
        bool system_little_endian = isSystemLittleEndian();
        bool need_swap = (little_endian != system_little_endian);

        // Read binary data
        size_t total_floats = static_cast<size_t>(result.width) * 
                              static_cast<size_t>(result.height) * 
                              static_cast<size_t>(result.channels);
        result.data.resize(total_floats);

        file.read(reinterpret_cast<char*>(result.data.data()), 
                  static_cast<std::streamsize>(total_floats * sizeof(float)));

        if (!file) {
            result.error = "Failed to read pixel data";
            return result;
        }

        // Swap endianness if needed
        if (need_swap) {
            for (size_t i = 0; i < total_floats; i++) {
                result.data[i] = swapEndian(result.data[i]);
            }
        }

        // PFM is stored bottom-to-top, flip vertically to match Python's behavior
        flipVertical(result);

        result.valid = true;
        return result;
    }

private:
    static bool isSystemLittleEndian() {
        uint32_t test = 1;
        return *reinterpret_cast<uint8_t*>(&test) == 1;
    }

    static float swapEndian(float value) {
        uint32_t temp;
        std::memcpy(&temp, &value, sizeof(float));
        temp = ((temp & 0x000000FF) << 24) |
               ((temp & 0x0000FF00) << 8)  |
               ((temp & 0x00FF0000) >> 8)  |
               ((temp & 0xFF000000) >> 24);
        float result;
        std::memcpy(&result, &temp, sizeof(float));
        return result;
    }

    static void flipVertical(PFMData& pfm) {
        size_t row_size = static_cast<size_t>(pfm.width) * static_cast<size_t>(pfm.channels);
        std::vector<float> temp_row(row_size);

        for (int y = 0; y < pfm.height / 2; y++) {
            size_t top_offset = static_cast<size_t>(y) * row_size;
            size_t bottom_offset = static_cast<size_t>(pfm.height - 1 - y) * row_size;

            // Swap rows
            std::memcpy(temp_row.data(), &pfm.data[top_offset], row_size * sizeof(float));
            std::memcpy(&pfm.data[top_offset], &pfm.data[bottom_offset], row_size * sizeof(float));
            std::memcpy(&pfm.data[bottom_offset], temp_row.data(), row_size * sizeof(float));
        }
    }
};
