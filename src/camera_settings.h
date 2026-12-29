#pragma once
#include "camera_features.h"
#include "menu_builder.h"

struct CameraSetting {
    const wchar_t* key;
    NativeMenu::Entry ui;
    float defaultValue;
    void (*changed)(float,uint32_t);
};
inline constexpr std::array<CameraSetting,NativeMenu::SettingCount> CameraSettings{{
    {L"FOV",{"Field of View","Adjust the camera field of view in degrees.",60,140,1,0},73,CameraFeatures::SetFov},
    {L"Distance",{"Camera Distance","Requested camera orbit radius in game units. 0 restores game-controlled distance.",0,8,0.5f,1},0,CameraFeatures::SetDistance},
    {L"VerticalOffset",{"Camera Vertical Offset","Move the camera up or down in world space. 0 restores the native offset.",-1.5f,1.5f,0.1f,1},0,CameraFeatures::SetVertical},
    {L"HorizontalOffset",{"Camera Horizontal Offset","Move the camera left or right relative to its orientation. 0 restores the native offset.",-1.5f,1.5f,0.1f,1},0,CameraFeatures::SetHorizontal},
    {L"ApplyInCutscenes",{"Apply Camera Settings in Cutscenes","Off preserves the game's camera during cinematic mode. Main and pause menus always use their native cameras.",0,1,1,0,true},0,CameraFeatures::SetCinematics}
}};
inline NativeMenu::Entries MakeMenu(const CameraFeatures::Availability& available) {
    NativeMenu::Entries entries{};
    const bool enabled[]={available.fov,available.distance,available.vertical,available.horizontal,true};
    for (std::size_t i=0;i<entries.size();++i) {
        entries[i]=CameraSettings[i].ui;
        entries[i].enabled=enabled[i];
    }
    return entries;
}
