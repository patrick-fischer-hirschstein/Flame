//
// Replacement of the HUD textures by upscaled png files
//

#ifndef FLAME_UPSCALED_TEXTURES_H
#define FLAME_UPSCALED_TEXTURES_H

#include <atomic>
#include <string>
#include <thread>

namespace patch::upscaled_textures {

    // name of the png that replaces the texture, relative to data\EngineTextures and without
    // extension. NULL if there is none or the replacement is switched off
    const char *findReplacement(const char *textureName);

    // the same for a png with more pixels than the engine can use, see large_textures.cpp
    const char *findLarge(const char *textureName);

    // writes the HUD textures of the texture cache as png files, if flame:hires:export-hud-textures
    // asks for it. does it once
    void exportOnce();

    // makes the upscaled files from the texture cache of the game, for the button of the launcher.
    // the work is done in a thread and has to be over before the game starts
    class Upscaler {
    public:
        enum State { Idle, Running, Finished, Failed };

        int total = 0;  // textures that can be made sharper, 0 if there is no texture cache
        int present = 0;  // of these with an upscaled file
        bool hasProgram = false;

        Upscaler();
        ~Upscaler();  // cancels and waits
        void refresh();  // reads the three values above again
        void start();  // makes the missing files only
        void cancel();

        State state() const { return _state; }
        int done() const { return _done; }
        int todo() const { return _todo; }  // time units like done(), 0 if there is nothing to show yet
        const std::string &error() const { return _error; }  // valid if the state is not Running

        static bool isEnabled();
        static void setEnabled(bool value);

    private:
        std::string run();  // text of the error, empty if everything is made

        std::thread _worker;
        std::atomic<State> _state = Idle;
        std::atomic<bool> _cancel = false;
        std::atomic<int> _done = 0;
        std::atomic<int> _todo = 0;
        std::string _error;
    };

}

#endif //FLAME_UPSCALED_TEXTURES_H
