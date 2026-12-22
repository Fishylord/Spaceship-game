// The player's screens: RmlUi documents in data/ui, drawn through NVRHI. A screen names the values it shows and the
// commands its buttons send, so a new one needs no C++.
//
//   <body data-model="inspector" q-source="/ships/{ship}/panel" q-rate="10">
//     <button id="kill" cmd="damage.set_component" arg-ship="{ship}" data-attr-arg-component="e.id" arg-health_frac="0">
#pragma once
#include "engine/shaders.h"
#include "engine/window.h"

namespace Rml { class Context; class ElementDocument; class Element; }

namespace ssg {

class Ui {
public:
    Ui(Gpu& gpu, Shaders& shaders, Access& access);  // adds the ui commands
    ~Ui();
    Ui(const Ui&) = delete;

    void files_changed() { reload_ = true; }         // any thread
    std::string ship;                                // what {ship} stands for
    bool feed(const InputEvent& e);                  // true if a screen used it
    void update(u32 width, u32 height);              // once a frame
    void upload(nvrhi::ICommandList* cmd);
    void draw(nvrhi::ICommandList* cmd, nvrhi::IFramebuffer* target);
    bool open(const std::string& screen) const;

private:
    struct Impl;
    struct Screen;
    Result show(const std::string& screen);
    void hide(const std::string& screen);
    void reload();
    void clicked(Rml::Element* element);
    std::string fill(std::string text) const;        // puts the ship's name in {ship}
    void publish();

    Gpu& gpu_;
    Shaders& shaders_;
    Access& access_;
    std::unique_ptr<Impl> impl_;
    std::map<std::string, std::unique_ptr<Screen>> screens_;
    std::atomic<bool> reload_{false};
    bool pointer_on_screen_ = false;
};

}  // namespace ssg
