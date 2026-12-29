#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

// -2 = never configured; -1 = explicitly reset to game-controlled.
// Both are distinct from legitimate numeric slider values.
// Integer step indices avoid inconsistent roundoff.
struct Range {
    float min, max, def, step;
    int steps;
    static bool Make(float min, float max, float def, float step, Range& out) {
        if (!std::isfinite(min) || !std::isfinite(max) || !std::isfinite(def) ||
            !std::isfinite(step) || step<=0 || min>=max || def<min || def>max ||
            std::abs(min)>100000 || std::abs(max)>100000) return false;
        double count=(double(max)-min)/step;
        if (count<1 || count>100000 || std::abs(count-std::round(count))>0.01) return false;
        double defaultTick=(double(def)-min)/step;
        if (std::abs(defaultTick-std::round(defaultTick))>0.01) return false;
        out={min,max,def,step,static_cast<int>(std::lround(count))};
        return true;
    }
    int Tick(float value) const {
        if (!std::isfinite(value)) return -1;
        return static_cast<int>(std::lround((double(std::clamp(value,min,max))-min)/step));
    }
    int SavedTick(float value) const {
        if (!std::isfinite(value) || value<min || value>max) return -1;
        int tick=Tick(value);
        return std::abs(double(Value(tick))-value) <= std::max(0.00001,double(step)*0.001) ? tick : -1;
    }
    float Value(int tick) const { return tick<0 ? def : std::clamp(min+tick*step,min,max); }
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
