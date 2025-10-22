#include <iostream>
#include <vector>
#include <cmath>
#include <limits>

// Suppress warnings from external libraries
#pragma warning(push, 0)
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

// Configure tinyexr to use miniz from tinyexr deps
#define TINYEXR_USE_MINIZ 1
#define TINYEXR_USE_STB_ZLIB 0
#define TINYEXR_USE_NANOZLIB 0
#define TINYEXR_USE_PIZ 0
#define TINYEXR_USE_ZFP 0
#define TINYEXR_USE_THREAD 0
#define TINYEXR_USE_OPENMP 0
#define TINYEXR_IMPLEMENTATION
#include "tinyexr.h"
#pragma warning(pop)

#include "formats/PFMReader.h"

// Constants from Python script
constexpr float MIN_HEIGHT = -3.5f;
constexpr float MAX_HEIGHT = 0.0f;
constexpr float THETA_CUT_A = 0.1f;
constexpr float THETA_CUT_B = 0.9f;
constexpr float THETA_ADJUST_STEP = 3.14159265358979323846f / 36.0f; // PI / 36
constexpr float PI = 3.14159265358979323846f;
constexpr float TWO_PI = 2.0f * PI;

struct Vertex3D {
    float x, y, z;        // Original 3D position
    float radius;         // sqrt(x² + z²)
    float theta;          // atan2(z, x)
    bool valid;           // false if NaN or out of height range
};

struct ImageFloat {
    std::vector<float> data; // RGB interleaved
    int width;
    int height;
};

// Preprocess vertices: compute cylindrical coords and filter by height
std::vector<Vertex3D> preprocessVertices(const PFMData& pfm) {
    std::vector<Vertex3D> vertices(static_cast<size_t>(pfm.width) * static_cast<size_t>(pfm.height));

    std::cout << "Preprocessing " << pfm.width << "x" << pfm.height << "x" << pfm.channels << " vertices..." << std::endl;

    for (int i = 0; i < pfm.height; i++) {
        for (int j = 0; j < pfm.width; j++) {
            size_t idx = static_cast<size_t>(i) * static_cast<size_t>(pfm.width) + static_cast<size_t>(j);
            size_t data_idx = idx * static_cast<size_t>(pfm.channels);

            Vertex3D& v = vertices[idx];
            v.x = pfm.data[data_idx + 0];
            v.y = pfm.data[data_idx + 1];
            v.z = pfm.data[data_idx + 2];

            // Filter by height
            if (v.y < MIN_HEIGHT || v.y > MAX_HEIGHT) {
                v.valid = false;
            } else {
                v.valid = true;
                // Compute cylindrical coordinates
                v.radius = std::sqrt(v.x * v.x + v.z * v.z);
                v.theta = std::atan2(v.z, v.x);
            }
        }
    }

    return vertices;
}

// Handle theta discontinuity (wrap around 0-2π boundary)
void handleThetaDiscontinuity(std::vector<Vertex3D>& vertices, int width, int height) {
    // Find min/max theta among valid vertices
    auto findMinMaxTheta = [&]() {
        float min_theta = std::numeric_limits<float>::max();
        float max_theta = std::numeric_limits<float>::lowest();
        
        for (const auto& v : vertices) {
            if (v.valid) {
                if (v.theta < min_theta) min_theta = v.theta;
                if (v.theta > max_theta) max_theta = v.theta;
            }
        }
        return std::make_pair(min_theta, max_theta);
    };

    // Python logic: while both min and max are near ±π, rotate by -π/36
    auto [min_theta, max_theta] = findMinMaxTheta();
    
    while (std::fabs(std::fabs(min_theta) - PI) < 0.1f && 
           std::fabs(std::fabs(max_theta) - PI) < 0.1f) {
        
        // Rotate all theta values by -π/36
        for (auto& v : vertices) {
            if (v.valid) {
                v.theta -= THETA_ADJUST_STEP;
                // Wrap to [0, 2π]
                v.theta = std::fmod(v.theta, TWO_PI);
                if (v.theta < 0) v.theta += TWO_PI;
            }
        }
        
        std::tie(min_theta, max_theta) = findMinMaxTheta();
    }

    std::cout << "Theta range: [" << min_theta << ", " << max_theta << "]" << std::endl;
}

// Generate UV map (R=theta, G=height, B=alpha)
ImageFloat generateUVMap(const std::vector<Vertex3D>& vertices, int width, int height,
                         const unsigned char* alpha_png, int alpha_width, int alpha_height) {
    
    std::cout << "Generating UV map..." << std::endl;

    ImageFloat img;
    img.width = width;
    img.height = height;
    img.data.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 3, 0.0f);

    // Find min/max theta and height for normalization
    float min_theta = std::numeric_limits<float>::max();
    float max_theta = std::numeric_limits<float>::lowest();
    
    for (const auto& v : vertices) {
        if (v.valid) {
            if (v.theta < min_theta) min_theta = v.theta;
            if (v.theta > max_theta) max_theta = v.theta;
        }
    }

    float theta_range = max_theta - min_theta;

    // Generate RGB values for each pixel
    for (int i = 0; i < height; i++) {
        for (int j = 0; j < width; j++) {
            // Invert Y axis: read from (height - 1 - i) instead of i
            size_t src_idx = static_cast<size_t>(height - 1 - i) * static_cast<size_t>(width) + static_cast<size_t>(j);
            size_t dst_idx = static_cast<size_t>(i) * static_cast<size_t>(width) + static_cast<size_t>(j);
            const Vertex3D& v = vertices[src_idx];

            float r, g, b;

            if (!v.valid) {
                // Invalid vertex → NaN-like behavior (set to 0 or handle appropriately)
                r = 0.0f;
                g = 0.0f;
            } else {
                // Normalize height: (y - min) / (max - min)
                g = (v.y - MIN_HEIGHT) / (MAX_HEIGHT - MIN_HEIGHT);

                // Normalize theta
                float normalized_theta = (v.theta - min_theta) / theta_range;

                // Apply theta cuts
                if (normalized_theta < THETA_CUT_A || normalized_theta > THETA_CUT_B) {
                    r = 1.0f;
                    g = 1.0f;
                } else {
                    // Remap to [0, 1] within cut range
                    r = (normalized_theta - THETA_CUT_A) / (THETA_CUT_B - THETA_CUT_A);
                }

                // Invert for final output (Python does 1.0 - value)
                r = 1.0f - r;
                g = 1.0f - g;
            }

            // Alpha channel from PNG (resized to match dimensions)
            // Nearest-neighbor sampling
            int alpha_x = (j * alpha_width) / width;
            int alpha_y = (i * alpha_height) / height;
            size_t alpha_idx = static_cast<size_t>(alpha_y) * static_cast<size_t>(alpha_width) + static_cast<size_t>(alpha_x);
            b = static_cast<float>(alpha_png[alpha_idx]) / 255.0f;

            // Store RGB (write to dst_idx, not src_idx)
            size_t data_idx = dst_idx * 3;
            img.data[data_idx + 0] = r;
            img.data[data_idx + 1] = g;
            img.data[data_idx + 2] = b;
        }
    }

    return img;
}

// Write EXR file using tinyexr
bool writeEXR(const ImageFloat& img, const char* filename) {
    std::cout << "Writing EXR: " << filename << std::endl;

    // Separate channels
    size_t pixel_count = static_cast<size_t>(img.width) * static_cast<size_t>(img.height);
    std::vector<float> r_channel(pixel_count);
    std::vector<float> g_channel(pixel_count);
    std::vector<float> b_channel(pixel_count);

    for (size_t i = 0; i < pixel_count; i++) {
        r_channel[i] = img.data[i * 3 + 0];
        g_channel[i] = img.data[i * 3 + 1];
        b_channel[i] = img.data[i * 3 + 2];
    }

    // Setup EXR image
    EXRHeader header;
    InitEXRHeader(&header);

    EXRImage image;
    InitEXRImage(&image);

    image.num_channels = 3;

    std::vector<float*> image_ptr(3);
    image_ptr[0] = &b_channel[0]; // B
    image_ptr[1] = &g_channel[0]; // G
    image_ptr[2] = &r_channel[0]; // R

    image.images = reinterpret_cast<unsigned char**>(image_ptr.data());
    image.width = img.width;
    image.height = img.height;

    header.num_channels = 3;
    header.channels = static_cast<EXRChannelInfo*>(malloc(sizeof(EXRChannelInfo) * static_cast<size_t>(header.num_channels)));
    
    // Channel names must be "B", "G", "R" for tinyexr
    strncpy_s(header.channels[0].name, sizeof(header.channels[0].name), "B", _TRUNCATE);
    strncpy_s(header.channels[1].name, sizeof(header.channels[1].name), "G", _TRUNCATE);
    strncpy_s(header.channels[2].name, sizeof(header.channels[2].name), "R", _TRUNCATE);

    header.pixel_types = static_cast<int*>(malloc(sizeof(int) * static_cast<size_t>(header.num_channels)));
    header.requested_pixel_types = static_cast<int*>(malloc(sizeof(int) * static_cast<size_t>(header.num_channels)));
    for (int i = 0; i < header.num_channels; i++) {
        header.pixel_types[i] = TINYEXR_PIXELTYPE_FLOAT;
        header.requested_pixel_types[i] = TINYEXR_PIXELTYPE_FLOAT;
    }

    // No compression (match Python)
    header.compression_type = TINYEXR_COMPRESSIONTYPE_NONE;

    const char* err = nullptr;
    int ret = SaveEXRImageToFile(&image, &header, filename, &err);

    if (ret != TINYEXR_SUCCESS) {
        std::cerr << "Error writing EXR: " << (err ? err : "unknown error") << std::endl;
        if (err) FreeEXRErrorMessage(err);
        free(header.channels);
        free(header.pixel_types);
        free(header.requested_pixel_types);
        return false;
    }

    free(header.channels);
    free(header.pixel_types);
    free(header.requested_pixel_types);

    return true;
}

void printUsage(const char* program) {
    std::cout << "Usage: " << program << " <input.pfm> <alpha.png> <output.exr>" << std::endl;
    std::cout << std::endl;
    std::cout << "Converts PFM geometry + PNG alpha mask to EXR UV map." << std::endl;
    std::cout << std::endl;
    std::cout << "Arguments:" << std::endl;
    std::cout << "  input.pfm   - Input PFM file containing 3D vertex positions" << std::endl;
    std::cout << "  alpha.png   - Input PNG file containing alpha mask (grayscale)" << std::endl;
    std::cout << "  output.exr  - Output EXR file (RGB float)" << std::endl;
    std::cout << std::endl;
    std::cout << "Output channels:" << std::endl;
    std::cout << "  R: Normalized theta (cylindrical angle)" << std::endl;
    std::cout << "  G: Normalized height (Y coordinate)" << std::endl;
    std::cout << "  B: Alpha mask from PNG" << std::endl;
    std::cout << std::endl;
    std::cout << "Note: Use exr_resize.exe to resize output if needed." << std::endl;
}

int main(int argc, char* argv[]) {
    if (argc < 4) {
        printUsage(argv[0]);
        return 1;
    }

    const char* pfm_file = argv[1];
    const char* png_file = argv[2];
    const char* exr_file = argv[3];

    std::cout << "==================================" << std::endl;
    std::cout << "PFM to EXR Converter" << std::endl;
    std::cout << "==================================" << std::endl;
    std::cout << "Input PFM: " << pfm_file << std::endl;
    std::cout << "Input PNG: " << png_file << std::endl;
    std::cout << "Output EXR: " << exr_file << std::endl;
    std::cout << std::endl;

    // Step 1: Read PFM
    std::cout << "[1/5] Reading PFM file..." << std::endl;
    PFMData pfm = PFMReader::read(pfm_file);
    if (!pfm.valid) {
        std::cerr << "Error reading PFM: " << pfm.error << std::endl;
        return 1;
    }
    std::cout << "PFM dimensions: " << pfm.width << "x" << pfm.height << "x" << pfm.channels << std::endl;

    // Step 2: Preprocess vertices
    std::cout << "\n[2/5] Preprocessing vertices..." << std::endl;
    std::vector<Vertex3D> vertices = preprocessVertices(pfm);
    handleThetaDiscontinuity(vertices, pfm.width, pfm.height);

    // Step 3: Load PNG alpha mask
    std::cout << "\n[3/5] Loading PNG alpha mask..." << std::endl;
    int png_width, png_height, png_channels;
    unsigned char* png_data = stbi_load(png_file, &png_width, &png_height, &png_channels, 1);
    if (!png_data) {
        std::cerr << "Error loading PNG: " << stbi_failure_reason() << std::endl;
        return 1;
    }
    std::cout << "PNG dimensions: " << png_width << "x" << png_height << std::endl;

    // Step 4: Generate UV map
    std::cout << "\n[4/5] Generating UV map..." << std::endl;
    ImageFloat uv_map = generateUVMap(vertices, pfm.width, pfm.height, png_data, png_width, png_height);

    // Step 5: Write EXR
    std::cout << "\n[5/5] Writing EXR file..." << std::endl;
    if (!writeEXR(uv_map, exr_file)) {
        stbi_image_free(png_data);
        return 1;
    }
    std::cout << "✓ Written: " << exr_file << std::endl;

    stbi_image_free(png_data);

    std::cout << "\n==================================" << std::endl;
    std::cout << "Conversion complete!" << std::endl;
    std::cout << "==================================" << std::endl;

    return 0;
}
