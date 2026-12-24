#include "reopen_sound.h"
#include <Windows.h>
#include <cstdio>
#include <dk2/sound/CSoundSystem.h>
#include <dk2_globals.h>
#include <patches/logging.h>

namespace {

    const DWORD retryMs = 2000;
    bool failed = false;
    int attempts = 0;
    DWORD lastTry = 0;

    // only failures are written: a silent game leaves a trace that can be looked at later
    void report(const char *text) {
        patch::log::err("sound: %s", text);
        FILE *f = fopen("flame\\sound.log", "a");
        if (!f) return;
        SYSTEMTIME t;
        GetLocalTime(&t);
        fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d %s\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, text);
        fclose(f);
    }

    void tryOpen() {
        dk2::CSoundSystem *sound = dk2::g_MySound_ptr;
        bool ok;
        if (failed || sound->v_sub_567210()) {
            if (failed) sound->v_fun_5677D0();  // a half opened mixer has to be closed before the next attempt
            ok = sound->v_fun_5677E0() != 0;
            // f4 = "sound is available". Without a mixer the update of the playing sounds would crash the game
            sound->f4 = ok;
        } else {
            // never opened since the start of the game: there is nothing that could be opened again
            sound->v_set_number_of_channels(dk2::MyResources_instance.soundCfg.numberOfChannels);
            return;
        }
        ++attempts;
        lastTry = GetTickCount();
        if (!ok && !failed) report("opening after a return to the game failed, trying again every two seconds");
        if (ok && failed) {
            char text[64];
            snprintf(text, sizeof(text), "opened again, attempt %d", attempts);
            report(text);
        }
        failed = !ok;
        if (ok) attempts = 0;
    }

}

void patch::reopen_sound::open() {
    tryOpen();
}

void patch::reopen_sound::tick() {
    if (!failed || GetTickCount() - lastTry < retryMs) return;
    tryOpen();
    if (!failed) dk2::MyResources_instance.soundCfg.readOrCreate();
}
