//
// Settings tab with the options that this fork adds to Flame
//

#ifndef FLAME_FORK_SECTION_H
#define FLAME_FORK_SECTION_H

struct OptionsSection;

namespace fork_section {

    bool isChanged(OptionsSection &options);
    void render(OptionsSection &options);

}

#endif //FLAME_FORK_SECTION_H
