#pragma once
#include "Enums/GbaScreen.h"
#include "Enums/GbaColorCorrection.h"
#include "Enums/GbaBorderImage.h"

#define DISPLAY_SETTINGS_GBA_SCREEN_BRIGHTNESS_MIN  1
#define DISPLAY_SETTINGS_GBA_SCREEN_BRIGHTNESS_MAX  16

#define DISPLAY_SETTINGS_GBA_DISPLAY_GAMMA_MIN      0
#define DISPLAY_SETTINGS_GBA_DISPLAY_GAMMA_MAX      4

class DisplaySettings
{
public:
    /// @brief Specifies the DS screen to display the GBA game on.
    GbaScreen gbaScreen = GbaScreen::Top;

    /// @brief Specifies the type of color correction to use.
    GbaColorCorrection gbaColorCorrection = GbaColorCorrection::None;

    /// @brief Specifies the precomputed display gamma setting if color correction is enabled.
    ///        Should be a value between 0 (brightest) and 4 (darkest).
    u16 gbaDisplayGamma = DISPLAY_SETTINGS_GBA_DISPLAY_GAMMA_MIN;

    /// @brief Specifies the master brightness setting to use for the display the GBA game on.
    ///        Should be a value between 1 (darkest) and 16 (brightest).
    u16 gbaScreenBrightness = DISPLAY_SETTINGS_GBA_SCREEN_BRIGHTNESS_MAX;

    /// @brief Horizontal centering offset.
    u16 centerOffsetX = 8;

    /// @brief Vertical centering offset.
    u16 centerOffsetY = 16;

    /// @brief Width of the visible screen area.
    u16 maskWidth = 240;

    /// @brief Height of the visible screen area.
    u16 maskHeight = 160;

    /// @brief Type of border image.
    GbaBorderImage borderImage = GbaBorderImage::Game;
};
