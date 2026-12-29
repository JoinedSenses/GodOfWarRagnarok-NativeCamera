#include "camera_settings.h"
#include "setting_state.h"
#include <cassert>
#include <iostream>
namespace CameraFeatures {
void SetFov(float,uint32_t) {}
void SetDistance(float,uint32_t) {}
void SetHeight(float,uint32_t) {}
void SetHorizontal(float,uint32_t) {}
void SetCinematics(float,uint32_t) {}
}
int main() {
    const auto entries=MakeMenu({true,true,true,true});
    assert(entries.size()==5);
    for (std::size_t i=0;i<entries.size();++i) {
        const auto& d=CameraSettings[i];
        Range r{};
        assert(entries[i].enabled && Range::Make(d.ui.min,d.ui.max,d.defaultValue,d.ui.step,r));
        assert(r.Value(SettingState::Missing)==d.defaultValue);
        assert(r.Value(SettingState::Reset)==d.defaultValue);
        assert(r.SavedTick(d.defaultValue)>=0);
        assert(r.SavedTick(d.ui.max)>=0);
        assert(r.SavedTick(d.ui.max+1)<0);
    }
    assert(entries[0].min==60 && entries[0].max==140 && CameraSettings[0].defaultValue==73);
    assert(entries[4].toggle && CameraSettings[4].defaultValue==0);
    const auto partial=MakeMenu({true,false,false,false});
    assert(partial[0].enabled && !partial[1].enabled && !partial[2].enabled && !partial[3].enabled && partial[4].enabled);
    std::cout<<"Fixed setting ranges, native reset defaults, toggle and feature availability passed.\n";
}
