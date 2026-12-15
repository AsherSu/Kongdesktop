#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>

namespace kongdesktop::codex {
enum class Event : unsigned { Submit, Permission, Resume, Stop, Interrupt };
// Only numeric snapshots cross the hook boundary. -1 means an unavailable quota.
struct TokenUsage {
    std::uint64_t input=0, output=0, cached=0, session=0;
    int fiveHourLeft=-1, weekLeft=-1;
    bool Valid() const {
        return session<=1000000000000000ULL && input<=session && output<=session-input &&
               cached<=input && fiveHourLeft>=-1 && fiveHourLeft<=100 && weekLeft>=-1 && weekLeft<=100;
    }
    bool HasQuota() const { return fiveHourLeft>=0 || weekLeft>=0; }
    bool Present() const { return session || HasQuota(); }
    bool operator==(const TokenUsage& other) const {
        return input==other.input && output==other.output && cached==other.cached && session==other.session &&
               fiveHourLeft==other.fiveHourLeft && weekLeft==other.weekLeft;
    }
};
struct Signal {
    Event event;
    std::uint64_t turn;
    std::wstring project;
    TokenUsage usage{};
};
struct Badge {
    unsigned running = 0, waiting = 0, unread = 0;
    bool Empty() const { return !running && !waiting && !unread; }
};
struct Task {
    std::uint64_t id, start, changed;
    std::wstring project;
    Event state;
    bool timed, unread = false;
    TokenUsage usage{};
    bool Active() const { return state != Event::Stop && state != Event::Interrupt; }
    std::wstring Duration(std::uint64_t now) const {
        if (!timed) return {};
        const auto seconds = ((Active() ? now : changed) - start) / 1000;
        return std::to_wstring(seconds / 60) + (seconds % 60 < 10 ? L":0" : L":") + std::to_wstring(seconds % 60);
    }
};

// All timestamps use the shell's monotonic clock. No transcript or raw tool data.
class Activities {
    std::deque<Task> tasks_;
public:
    const auto& Tasks() const { return tasks_; }
    const Task* Apply(const Signal& s, std::uint64_t now) {
        auto it = std::find_if(tasks_.begin(), tasks_.end(), [&](const Task& t){return t.id == s.turn;});
        Task task{s.turn, now, now, s.project, s.event, s.event == Event::Submit};
        if (it != tasks_.end()) {
            // A normal tool completion can refresh counters without changing
            // selection, elapsed time, list order or popup state.
            if (s.event==Event::Resume && it->Active() && it->state!=Event::Permission &&
                s.usage.Present() && !(s.usage==it->usage)) {
                it->usage=s.usage;
                return &*it;
            }
            // A tool result after a permission prompt ends the waiting state.
            if (!it->Active() || s.event == Event::Submit || it->state == s.event ||
                (s.event == Event::Resume && it->state != Event::Permission)) return nullptr;
            task = *it;
            task.changed = now;
            task.state = s.event;
            tasks_.erase(it);
        } else if (s.event == Event::Resume) return nullptr;
        if (s.usage.Present()) task.usage=s.usage;
        task.unread = s.event == Event::Stop;
        tasks_.push_front(std::move(task));
        if (tasks_.size() > 32) {
            auto old = std::find_if(tasks_.rbegin(), tasks_.rend(), [](const Task& t){return !t.Active() && !t.unread;});
            if (old == tasks_.rend() || old->id == s.turn) tasks_.pop_back();
            else tasks_.erase(std::prev(old.base()));
        }
        return &tasks_.front();
    }
    bool Expire(std::uint64_t now) {
        const auto size = tasks_.size();
        tasks_.erase(std::remove_if(tasks_.begin(), tasks_.end(), [&](const Task& t) {
            return now - t.changed >= (t.Active() ? 6 : 24) * 3600000ULL;
        }), tasks_.end());
        return tasks_.size() != size;
    }
    void Read(std::uint64_t id) {
        for (auto& task : tasks_) if (!id || task.id == id) task.unread = false;
    }
    void Remove(std::uint64_t id) {
        tasks_.erase(std::remove_if(tasks_.begin(), tasks_.end(), [&](const Task& t){return t.id == id;}), tasks_.end());
    }
    Badge Counts() const {
        Badge b;
        for (const auto& t : tasks_) {
            if (t.state == Event::Permission) ++b.waiting;
            else if (t.Active()) ++b.running;
            else if (t.unread) ++b.unread;
        }
        return b;
    }
};
}
