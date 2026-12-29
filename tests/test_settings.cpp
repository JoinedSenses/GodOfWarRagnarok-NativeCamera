#include "camera_settings.h"
#include "setting_state.h"
#include <cassert>
#include <iostream>
#include <string_view>
#include <string>
namespace CameraFeatures {
void SetFov(float,uint32_t) {}
void SetDistance(float,uint32_t) {}
void SetVertical(float,uint32_t) {}
void SetHorizontal(float,uint32_t) {}
void SetCinematics(float,uint32_t) {}
}
int main() {
    const auto entries=MakeMenu({true,true,true,true});
    assert(entries.size()==5);
    for (std::size_t i=0;i<entries.size();++i) {
        const auto& d=CameraSettings[i];
        Range r{};
        assert(entries[i].enabled && Range::Make(d.ui.min,d.ui.max,d.defaultValue,d.ui.step,d.ui.decimals,r));
        assert(r.Value(SettingState::Missing)==d.defaultValue);
        assert(r.Value(SettingState::Reset)==d.defaultValue);
        assert(r.SavedTick(d.defaultValue)>=0);
        assert(r.SavedTick(d.ui.max)>=0);
        assert(r.SavedTick(d.ui.max+1)<0);
        // All legal values round-trip with exactly the configured precision.
        for (int tick=0;tick<=r.steps;++tick) {
            const float value=r.Value(tick);
            assert(r.Tick(value)==tick && r.SavedTick(value)==tick);
            if (value==0) assert(!std::signbit(value));
            char buf[64]{};
            const auto result=r.Format(buf,buf+sizeof(buf),tick);
            assert(result.ec==std::errc{});
            const auto parsed=r.Parse(buf,result.ptr);
            assert(parsed.tick==tick && parsed.canonical);
            const std::string_view text(buf,static_cast<std::size_t>(result.ptr-buf));
            assert(text!="-0.0");
            const auto dot=text.find('.');
            if (d.ui.decimals) assert(dot!=std::string_view::npos && text.size()-dot-1==d.ui.decimals);
            else assert(dot==std::string_view::npos);
        }
    }
    assert(entries[0].min==60 && entries[0].max==140 && CameraSettings[0].defaultValue==73);
    assert(std::wstring_view(CameraSettings[2].key)==L"VerticalOffset");
    assert(std::wstring_view(CameraSettings[3].key)==L"HorizontalOffset");
    assert(std::string_view(entries[2].name)=="Camera Vertical Offset");
    assert(std::string_view(entries[3].name)=="Camera Horizontal Offset");
    assert(entries[2].min==-1.5f && entries[2].max==1.5f && entries[2].step==0.1f);
    assert(CameraSettings[2].defaultValue==0);
    assert(entries[4].toggle && CameraSettings[4].defaultValue==0);
    Range offset{};
    assert(Range::Make(-1.5f,1.5f,0,0.1f,1,offset));
    assert(!Range::Make(-1.5f,1.5f,0,0.1f,0,offset));
    auto parse=[&](std::string_view v){return offset.Parse(v.data(),v.data()+v.size());};
    for (const auto* legacy:{"0.39999999","0.4000001","-0.0","-0.0000001"}) {
        const auto loaded=parse(legacy);
        assert(loaded.tick>=0 && !loaded.canonical);
        SettingState state;
        state.Initialize(loaded.tick,loaded.canonical);
        std::string written;
        assert(state.PersistIfChanged([&](int t){
            char buf[64]; const auto r=offset.Format(buf,buf+sizeof(buf),t);
            assert(r.ec==std::errc{});
            written.assign(buf,r.ptr); return true;
        }).status==SettingState::SaveStatus::Saved);
        assert(written==(legacy[0]=='-'?"0.0":"0.4"));
        assert(state.PersistIfChanged([](int){std::abort();return false;}).status==SettingState::SaveStatus::Unchanged);
    }
    assert(parse("0.4").canonical && parse("0.0").canonical);
    assert(parse("0.35").tick<0 && parse("abc").tick<0 && parse("0.4abc").tick<0);
    assert(parse("nan").tick<0 && parse("inf").tick<0);
    // Exercise repeated native +/-0.1 input (single-precision) through the
    // same normalization used by the slider wrapper.
    float value=offset.Value(0);
    for (int repeat=0;repeat<50;++repeat) {
        for (int t=1;t<=offset.steps;++t) {
            value=offset.Value(offset.Tick(value+0.1f));
            assert(value==offset.Value(t));
            if (t==15) assert(value==0 && !std::signbit(value));
        }
        for (int t=offset.steps-1;t>=0;--t) {
            value=offset.Value(offset.Tick(value-0.1f));
            assert(value==offset.Value(t));
            if (t==15) assert(value==0 && !std::signbit(value));
        }
    }
    const auto partial=MakeMenu({true,false,false,false});
    assert(partial[0].enabled && !partial[1].enabled && !partial[2].enabled && !partial[3].enabled && partial[4].enabled);
    std::cout<<"Fixed setting ranges, native reset defaults, toggle, canonical decimal persistence, slider step traversal and feature availability passed.\n";
}
