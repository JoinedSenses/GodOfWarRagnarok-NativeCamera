#pragma once
#include <algorithm>
#include <atomic>
#include <charconv>
#include <cmath>
#include <mutex>

// -2 = never configured; -1 = explicitly reset to game-controlled.
// Both are distinct from legitimate numeric slider values.
// Integer step indices avoid inconsistent roundoff.
struct Range {
    float min, max, def, step;
    int steps, scale, minUnits, stepUnits;
    unsigned decimals;
    static bool Make(float min, float max, float def, float step, unsigned decimals, Range& out) {
        if (!std::isfinite(min) || !std::isfinite(max) || !std::isfinite(def) ||
            !std::isfinite(step) || step<=0 || min>=max || def<min || def>max ||
            std::abs(min)>100000 || std::abs(max)>100000 ||
            step>double(max)-min || decimals>2) return false;
        const int scale=decimals==0?1:decimals==1?10:100;
        const auto units=[scale](float value) { return static_cast<int>(std::lround(double(value)*scale)); };
        const auto aligned=[scale](float value,int n) { return std::abs(double(value)*scale-n)<=0.01; };
        const int lo=units(min), hi=units(max), initial=units(def), delta=units(step);
        if (!aligned(min,lo) || !aligned(max,hi) || !aligned(def,initial) || !aligned(step,delta) ||
            delta<=0 || hi<=lo || (hi-lo)%delta || (initial-lo)%delta ||
            (hi-lo)/delta>100000) return false;
        out={min,max,static_cast<float>(initial)/scale,step,(hi-lo)/delta,scale,lo,delta,decimals};
        return true;
    }
    int Tick(float value) const {
        if (!std::isfinite(value)) return -1;
        return std::clamp(static_cast<int>(std::lround(
            (double(std::clamp(value,min,max))*scale-minUnits)/stepUnits)),0,steps);
    }
    int SavedTick(float value) const {
        if (!std::isfinite(value) || value<min || value>max) return -1;
        int tick=Tick(value);
        return std::abs(double(Value(tick))-value) <= std::max(0.00001,double(step)*0.001) ? tick : -1;
    }
    float Value(int tick) const {
        if (tick<0) return def;
        // Convert the exact decimal grid to a float only once, rather than
        // adding binary-float deltas. Zero always has a positive sign.
        return static_cast<float>(minUnits+std::min(tick,steps)*stepUnits)/scale;
    }
    std::to_chars_result Format(char* first,char* last,int tick) const {
        return std::to_chars(first,last,Value(tick),std::chars_format::fixed,static_cast<int>(decimals));
    }
    struct SavedNumber { int tick; bool canonical; };
    SavedNumber Parse(const char* first,const char* last) const {
        float value{};
        const auto result=std::from_chars(first,last,value,std::chars_format::general);
        if (result.ec!=std::errc{} || result.ptr!=last) return {-1,false};
        const int tick=SavedTick(value);
        if (tick<0) return {-1,false};
        char canonical[64]{};
        const auto formatted=Format(canonical,canonical+sizeof(canonical),tick);
        return {tick,formatted.ec==std::errc{} && std::equal(first,last,canonical,formatted.ptr)};
    }
};

class SettingState {
public:
    static constexpr int Missing=-2, Reset=-1;
    enum class SaveStatus { Unchanged, Saved, Failed };
    struct SaveResult { SaveStatus status; int tick; };
    void Initialize(int tick, bool persisted) {
        current_.store(tick, std::memory_order_relaxed); lastSaved_=persisted ? tick : Missing;
    }
    int Get() const noexcept { return current_.load(std::memory_order_relaxed); }
    // Serialize the feature's callback with other setters, so its hot-path
    // value cannot be left out of order by concurrent UI callbacks.
    template<class Changed> void Set(int tick, Changed&& changed) {
        std::lock_guard<std::mutex> lock(changeMutex_);
        if (tick<Reset || tick==Get()) return;
        changed(tick);
        current_.store(tick,std::memory_order_relaxed);
    }
    template<class Writer> SaveResult PersistIfChanged(Writer&& writer) {
        std::lock_guard<std::mutex> lock(saveMutex_);
        int tick=Get();
        if (tick<Reset || tick==lastSaved_) return {SaveStatus::Unchanged,tick};
        if (!writer(tick)) return {SaveStatus::Failed,tick};
        lastSaved_=tick; return {SaveStatus::Saved,tick};
    }
private:
    std::atomic<int> current_{Missing};
    std::mutex changeMutex_, saveMutex_;
    int lastSaved_=Missing;
};
