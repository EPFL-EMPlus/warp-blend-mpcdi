///////////////////////////////////////////////////////////////////////////////
// WarpBlendController.cpp
// 
// Implementation of high-level warp & blend controller
///////////////////////////////////////////////////////////////////////////////

#include "WarpBlendController.h"
#include <iostream>
#include <Windows.h>

///////////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
///////////////////////////////////////////////////////////////////////////////

WarpBlendController::WarpBlendController()
    : m_initialized(false)
    , m_filesLoaded(false)
    , m_parser(std::make_unique<MPCDIParser>())
    , m_nvapi(std::make_unique<NVAPIWrapper>())
{
}

WarpBlendController::~WarpBlendController()
{
    // Cleanup handled by unique_ptr
}

///////////////////////////////////////////////////////////////////////////////
// Initialization
///////////////////////////////////////////////////////////////////////////////

bool WarpBlendController::initialize()
{
    if (m_initialized) {
        return true;
    }

    // Initialize NVAPI
    if (!m_nvapi->initialize()) {
        setError("NVAPI initialization failed: " + m_nvapi->getError());
        return false;
    }

    // Enumerate GPUs and displays
    if (m_nvapi->enumerateGPUs() == 0) {
        setError("No NVIDIA GPUs found");
        return false;
    }

    if (m_nvapi->enumerateDisplays() == 0) {
        setError("No active displays found");
        return false;
    }

    m_initialized = true;
    return true;
}

///////////////////////////////////////////////////////////////////////////////
// File Loading
///////////////////////////////////////////////////////////////////////////////

bool WarpBlendController::loadWarpBlendFiles(const std::string& exrPath, const std::string& pngPath, bool extractBlend)
{
    if (!m_initialized) {
        setError("Controller not initialized");
        return false;
    }

    // Load files
    if (!m_parser->loadFiles(exrPath, pngPath, extractBlend)) {
        setError("Failed to load files: " + m_parser->getError());
        return false;
    }

    m_filesLoaded = true;
    return true;
}

///////////////////////////////////////////////////////////////////////////////
// Enable/Disable
///////////////////////////////////////////////////////////////////////////////

bool WarpBlendController::enable()
{
    if (!m_initialized) {
        setError("Controller not initialized");
        return false;
    }

    if (!m_filesLoaded) {
        setError("No files loaded. Call loadWarpBlendFiles() first");
        return false;
    }

    // Get primary display
    NvU32 displayId = getPrimaryDisplayId();
    if (displayId == 0) {
        setError("No primary display found");
        return false;
    }

    // Get loaded data
    const MPCDIData& data = m_parser->getData();
    const MPCDIRegion& region = data.getPrimaryRegion();

    // Apply warp and blend
    if (!m_nvapi->applyWarpAndBlend(displayId, region)) {
        setError("Failed to apply warp & blend: " + m_nvapi->getError());
        return false;
    }

    return true;
}

bool WarpBlendController::disable()
{
    if (!m_initialized) {
        setError("Controller not initialized");
        return false;
    }

    // Get primary display
    NvU32 displayId = getPrimaryDisplayId();
    if (displayId == 0) {
        setError("No primary display found");
        return false;
    }

    return disableDisplay(displayId);
}

bool WarpBlendController::disableDisplay(NvU32 displayId)
{
    if (!m_initialized) {
        setError("Controller not initialized");
        return false;
    }

    // Remove warp and blend
    if (!m_nvapi->removeWarpAndBlend(displayId)) {
        setError("Failed to remove warp & blend: " + m_nvapi->getError());
        return false;
    }

    return true;
}

bool WarpBlendController::isEnabled() const
{
    if (!m_initialized) {
        return false;
    }

    // Get primary display
    NvU32 displayId = getPrimaryDisplayId();
    if (displayId == 0) {
        return false;
    }

    // Check if display has warp or blend active
    const DisplayInfo* display = m_nvapi->getDisplayById(displayId);
    if (!display) {
        return false;
    }

    return (display->hasWarp || display->hasBlend);
}

///////////////////////////////////////////////////////////////////////////////
// Access
///////////////////////////////////////////////////////////////////////////////

const MPCDIData* WarpBlendController::getData() const
{
    if (!m_filesLoaded) {
        return nullptr;
    }
    return &m_parser->getData();
}

///////////////////////////////////////////////////////////////////////////////
// Internal Helpers
///////////////////////////////////////////////////////////////////////////////

void WarpBlendController::setError(const std::string& error)
{
    m_lastError = error;
}

NvU32 WarpBlendController::getPrimaryDisplayId() const
{
    const std::vector<DisplayInfo>& displays = m_nvapi->getDisplays();
    if (displays.empty()) {
        return 0;
    }
    return displays[0].displayId;
}
