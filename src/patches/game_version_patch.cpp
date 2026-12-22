//
// Created by DiaLight on 06.08.2024.
//

#include "game_version_patch.h"
#include "fork_name.h"
#include <Windows.h>
#include <cstdio>
#include <cstring>

bool patch::game_version_patch::enabled = true;

EXTERN_C __declspec(dllexport) char Flame_version[64] = {'\0', '1'};

char *patch::game_version_patch::getFileVersion() {
    if(!enabled) return nullptr;
    if(Flame_version[0] == '\0') return nullptr;
    // the loader writes " V1.7 flame\n build <commit>". the name of the fork comes after the name of flame
    static char version[sizeof(Flame_version)] = {};
    if(version[0] == '\0') {
        const int first = (int) strcspn(Flame_version, "\n");
        snprintf(version, sizeof(version), "%.*s " FLAME_FORK_NAME "%s", first, Flame_version, Flame_version + first);
    }
    return version;
}
