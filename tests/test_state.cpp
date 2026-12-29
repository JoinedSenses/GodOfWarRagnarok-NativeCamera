#include "setting_state.h"
#include <array>
#include <cassert>
#include <iostream>
#include <vector>
int main() {
    Range fov{},distance{};
    assert(Range::Make(60,140,73,1,0,fov));
    assert(Range::Make(0,8,0,0.5f,1,distance));
    assert(!Range::Make(0,8,0,0,1,distance));
    assert(distance.Tick(3.5f)==7 && distance.Value(7)==3.5f);
    assert(distance.Tick(-3)==0 && distance.Tick(20)==16);
    assert(distance.SavedTick(3.3f)==-1 && distance.SavedTick(3.5f)==7);
    assert(fov.Value(-1)==73 && fov.SavedTick(0)==-1);
    SettingState s;
    s.Initialize(SettingState::Missing,false);
    std::vector<int> writes,changes;
    auto write=[&](int tick){writes.push_back(tick);return true;};
    auto changed=[&](int tick){changes.push_back(tick);};
    using Status=SettingState::SaveStatus;
    assert(s.PersistIfChanged(write).status==Status::Unchanged);
    for (int i=1;i<=16;++i) s.Set(i,changed);
    assert(writes.empty() && changes.size()==16);
    assert(s.PersistIfChanged(write).status==Status::Saved && writes.back()==16);
    assert(s.PersistIfChanged(write).status==Status::Unchanged);
    s.Set(0,changed);
    assert(s.PersistIfChanged([](int){return false;}).status==Status::Failed);
    assert(s.PersistIfChanged(write).status==Status::Saved && writes.back()==0);
    s.Set(0,changed); assert(changes.size()==17);
    s.Set(SettingState::Reset,changed);
    assert(s.PersistIfChanged(write).status==Status::Saved && writes.back()==SettingState::Reset);
    assert(s.PersistIfChanged(write).status==Status::Unchanged);
    s.Set(13,changed); // explicit default numeric choice, not reset
    assert(s.PersistIfChanged(write).status==Status::Saved && writes.back()==13);
    // All five camera options share the same independent deferred-save path.
    std::array<SettingState,5> camera;
    std::array<int,5> persisted{};
    for (auto& setting:camera) setting.Initialize(SettingState::Missing,false);
    // FOV, distance, vertical offset, horizontal offset, and boolean toggle.
    const std::array<int,5> selected{30,9,2,0,1};
    for (std::size_t i=0;i<camera.size();++i) camera[i].Set(selected[i],[](int){});
    for (std::size_t i=0;i<camera.size();++i) {
        assert(camera[i].PersistIfChanged([&](int t){persisted[i]=t;return true;}).status==Status::Saved);
        assert(camera[i].PersistIfChanged([](int){std::abort();return false;}).status==Status::Unchanged);
    }
    assert(persisted==selected);
    std::array<SettingState,5> reopened;
    for (std::size_t i=0;i<reopened.size();++i) {
        reopened[i].Initialize(persisted[i],true);
        assert(reopened[i].Get()==selected[i]);
        assert(reopened[i].PersistIfChanged([](int){std::abort();return false;}).status==Status::Unchanged);
    }
    SettingState savedReset; savedReset.Initialize(SettingState::Reset,true);
    assert(savedReset.PersistIfChanged(write).status==Status::Unchanged);
    SettingState saved; saved.Initialize(13,true);
    assert(saved.PersistIfChanged(write).status==Status::Unchanged);
    std::cout<<"State: per-setting changes, reset-to-zero, five settings, reopening, retry, and deferred saves passed.\n";
}
