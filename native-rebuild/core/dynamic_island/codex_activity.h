#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <cctype>

namespace kongdesktop::codex {
enum class Event : unsigned { Submit, Permission, Resume, Stop, Interrupt, RequestFailed, ModelCompleted };
constexpr std::uint64_t HistoryBit = 1ULL << 63;
inline std::uint64_t TurnKey(const std::string& session,const std::string& turn) {
    return std::hash<std::string>{}(session + '\0' + turn) & ~HistoryBit;
}
inline bool SessionIdValid(std::string_view session) {
    if (session.size()!=36 || session[14]!='7') return false;
    for (size_t i=0;i<session.size();++i) {
        if (i==8 || i==13 || i==18 || i==23) { if (session[i]!='-') return false; }
        else if (!std::isxdigit(static_cast<unsigned char>(session[i]))) return false;
    }
    return true;
}
inline bool TurnIdValid(std::string_view turn) {
    return !turn.empty() && turn.size()<=256 && turn.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")==turn.npos;
}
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
    std::string session, turnId;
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
    std::string session, turnId;
    std::uint64_t revision=0;
    bool unconfirmed=false;
    bool Active() const { return state != Event::Stop && state != Event::Interrupt && state != Event::RequestFailed; }
    bool NeedsCheck() const { return !session.empty() && (Active() || state==Event::RequestFailed); }
    std::wstring Duration(std::uint64_t now) const {
        if (!timed) return {};
        const auto seconds = ((Active() ? now : changed) - start) / 1000;
        return std::to_wstring(seconds / 60) + (seconds % 60 < 10 ? L":0" : L":") + std::to_wstring(seconds % 60);
    }
};

// All timestamps use the shell's monotonic clock. No transcript or raw tool data.
class Activities {
    std::deque<Task> tasks_;
    std::uint64_t revision_=0;
public:
    const auto& Tasks() const { return tasks_; }
    const Task* Apply(const Signal& s, std::uint64_t now) {
        auto it = std::find_if(tasks_.begin(), tasks_.end(), [&](const Task& t){return t.id == s.turn;});
        Task task{s.turn, now, now, s.project, s.event, s.event == Event::Submit};
        if (it != tasks_.end()) {
            if (it->state==Event::Stop || it->state==Event::Interrupt || s.event==Event::Submit) return nullptr;
            // Model retries and permission prompts have independent completion events.
            if (s.event==Event::ModelCompleted && it->state!=Event::RequestFailed) {
                if (it->state==Event::Permission) return nullptr;
                it->revision=++revision_;
                if (!it->unconfirmed) return nullptr;
                it->unconfirmed=false;
                return &*it;
            }
            if (s.event==Event::Resume && it->state!=Event::Permission) {
                if (!it->Active()) return nullptr;
                it->revision=++revision_;
                if (!it->unconfirmed && (!s.usage.Present() || s.usage==it->usage)) return nullptr;
                it->unconfirmed=false;
                if (s.usage.Present()) it->usage=s.usage;
                return &*it;
            }
            if (it->state==s.event) return nullptr;
            task = *it;
            task.changed = now;
            task.state = s.event==Event::ModelCompleted ? Event::Resume : s.event;
            tasks_.erase(it);
        } else if (s.event==Event::Resume || s.event==Event::ModelCompleted) return nullptr;
        if (!s.session.empty()) { task.session=s.session; task.turnId=s.turnId; }
        task.revision=++revision_;
        task.unconfirmed=false;
        if (s.usage.Present()) task.usage=s.usage;
        task.unread = s.event == Event::Stop || s.event == Event::RequestFailed;
        tasks_.push_front(std::move(task));
        if (tasks_.size() > 32) {
            auto old = std::find_if(tasks_.rbegin(), tasks_.rend(), [](const Task& t){return !t.Active() && !t.unread;});
            if (old == tasks_.rend() || old->id == s.turn) tasks_.pop_back();
            else tasks_.erase(std::prev(old.base()));
        }
        return &tasks_.front();
    }
    const Task* Reconcile(std::uint64_t id,std::uint64_t revision,std::optional<Event> outcome,std::uint64_t now) {
        for (auto& task:tasks_) {
            if (task.id!=id || task.revision!=revision || !task.NeedsCheck()) continue;
            if (!outcome || *outcome==task.state) {
                const bool uncertain=!outcome && task.Active();
                if (task.unconfirmed==uncertain) return nullptr;
                task.unconfirmed=uncertain;
                return &task;
            }
            return Apply({*outcome,id,{}},now);
        }
        return nullptr;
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
