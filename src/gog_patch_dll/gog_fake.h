//
// Created by DiaLight on 20.01.2023.
//

#ifndef EMBER_GOG_FAKE_H
#define EMBER_GOG_FAKE_H

#include <Windows.h>
#include <ddraw.h>

namespace gog {

    void fakeInit();

    LPDIRECTDRAWSURFACE4 Fake_CreateZBuf(DWORD width, DWORD height);
    void Fake_Redraw();

    // Surfaces in video memory get lost when the game leaves the screen (Alt+Tab, minimize).
    // Restores them as soon as the game has the screen again. false: nothing got restored
    bool Fake_RestoreLostSurfaces();
    void Fake_InitRenderRect();

}

#endif //EMBER_GOG_FAKE_H
