// The splash screen of the graphical menu (RP2350). The text menu's is in splash.cpp.
#include "menu_gfx.h"
#if FRENS_GFX_MENU
#include "splash_picture.h"
#include "metadata_code.h"
#include "repo_code.h"

void splashPage(MenuGfx::Splash &page)
{
    static const MenuGfx::Credit credits[] = {
        {"Emulator", "@jay_kumogata"},
        {"Pico port", "@shuichi_takano"},
#if HSTX
        {"HDMI driver", "fliperama86"},
#endif
        {"Menu system & SD card", "@frenskefrens"},
        {"NES/WII controllers", "@PaintYourDragon"},
        {nullptr, "@adafruit"},
        {"PCB design", "@johnedgarpark"},
        {nullptr, "DynaMight"},
        {"3D case & artwork", "DynaMight"},
    };
    page.picture = &splashPicture;
    page.clip = &splashPictureClip;
    page.title = "Pico-InfoNES+";
    page.subtitle = "NES emulator for RP2350";
    page.credits = credits;
    page.creditCount = sizeof(credits) / sizeof(credits[0]);
    page.link = "github.com/PicoPlus-devel/pico-infonesPlus";
    page.metadata = &metadataCode;
    page.repo = &repoCode;
}
#endif
