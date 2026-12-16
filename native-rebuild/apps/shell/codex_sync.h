#pragma once
#include "apps/codex_bridge/usage.h"
#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <thread>
#include <vector>

namespace kongdesktop::codex {
// The caller supplies the complete allowlist. Never infer a turn from file order,
// message contents, tool exit codes or an idle period.
using Outcomes = std::map<std::string,std::optional<Event>>;
inline void ReadOutcomes(std::string_view tail,const std::string& session,Outcomes& turns,bool complete=true) {
    if (!complete) {
        const auto first=tail.find('\n');
        if (first==tail.npos) return;
        tail.remove_prefix(first+1);
    }
    while (!tail.empty()) {
        const auto end=tail.find('\n');
        if (end==tail.npos) break; // A writer may still be appending this line.
        const auto line=tail.substr(0,end);
        tail.remove_prefix(end+1);
        const auto prefix=line.substr(0,256);
        if (prefix.find("\"event_msg\"")==prefix.npos ||
            (prefix.find("\"task_complete\"")==prefix.npos && prefix.find("\"turn_aborted\"")==prefix.npos &&
             prefix.find("\"task_started\"")==prefix.npos && prefix.find("\"turn_failed\"")==prefix.npos)) continue;
        const auto msg=nlohmann::json::parse(line,nullptr,false);
        if (!msg.is_object() || !msg.contains("type") || msg["type"]!="event_msg" ||
            !msg.contains("payload") || !msg["payload"].is_object()) continue;
        const auto& p=msg["payload"];
        if (!p.contains("turn_id") || !p["turn_id"].is_string() || !p.contains("type") ||
            (p.contains("thread_id") && p["thread_id"]!=session) ||
            (p.contains("session_id") && p["session_id"]!=session)) continue;
        const auto it=turns.find(p["turn_id"].get_ref<const std::string&>());
        if (it==turns.end()) continue;
        auto& result=it->second;
        if (p["type"]=="task_started") result.reset();
        else if (p["type"]=="turn_aborted") result=Event::Interrupt;
        else if (p["type"]=="turn_failed") result=Event::RequestFailed;
        else if (p["type"]=="task_complete") {
            result.reset();
            if (p.contains("status")) {
                if (p["status"]=="failed") { result=Event::RequestFailed; continue; }
                if (p["status"]=="cancelled" || p["status"]=="interrupted") { result=Event::Interrupt; continue; }
                if (p["status"]!="completed") continue;
            }
            if (p.contains("error") && !p["error"].is_null()) {
                const auto& error=p["error"];
                if ((error.is_object() && !error.empty()) || (error.is_string() && error!=""))
                    result=Event::RequestFailed;
                continue;
            }
            if (p.contains("last_agent_message") && !p["last_agent_message"].is_string()) continue;
            result=Event::Stop;
        }
    }
}

// Owned entirely by the UI thread. Only a snapshot and its result outlive a poll.
class StatusSync {
    struct Result {
        std::uint64_t id,revision;
        std::optional<Event> outcome;
        bool checked=false;
    };
    struct Batch {
        std::atomic<bool> cancelled{false},done{false};
        std::vector<Result> results;
        std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    };
    std::shared_ptr<Batch> batch_;
    std::uint64_t due_=0;
    static constexpr std::uint64_t Interval=10*60*1000;
public:
    void Reset() {
        if (batch_) batch_->cancelled=true;
        batch_.reset();
        due_=0;
    }
    ~StatusSync() { Reset(); }
    void Poll(Activities& activities,std::uint64_t now,bool& changed,std::uint64_t& focus) {
        if (batch_ && !batch_->done && std::chrono::steady_clock::now()>=batch_->deadline) {
            batch_->cancelled=true;
        }
        if (batch_ && batch_->done) {
            if (!batch_->cancelled) {
                for (const auto& result:batch_->results) {
                    if (!result.checked) continue;
                    const auto task=activities.Reconcile(result.id,result.revision,result.outcome,now);
                    if (!task) continue;
                    changed=true;
                    if (result.outcome && (!focus || *result.outcome==Event::RequestFailed)) focus=task->id;
                }
            }
            batch_.reset();
        }
        const auto& tasks=activities.Tasks();
        if (std::none_of(tasks.begin(),tasks.end(),[](const Task& task){return task.NeedsCheck();})) {
            Reset();
            return;
        }
        if (!due_) due_=now+Interval;
        if (now<due_ || batch_) return;
        due_=now+Interval;
        // Read each session once, even when several of its turns need repair.
        std::map<std::string,Outcomes> sessions;
        auto work=std::make_shared<Batch>();
        for (const auto& task:tasks) if (task.NeedsCheck()) {
            sessions[task.session].emplace(task.turnId,std::nullopt);
            work->results.push_back({task.id,task.revision,{}});
        }
        // The worker never touches a window or the session. A slow filesystem
        // cannot block teardown, and a late result cannot resurrect a task.
        try {
            std::thread([work,sessions=std::move(sessions)]() mutable {
                for (auto& [session,turns]:sessions) {
                    if (work->cancelled || std::chrono::steady_clock::now()>=work->deadline) break;
                    try {
                        bool complete=false;
                        const auto data=SessionTail(session,4*1024*1024,complete);
                        if (data.empty() || work->cancelled) continue;
                        ReadOutcomes(data,session,turns,complete);
                        if (std::chrono::steady_clock::now()>=work->deadline) break;
                        for (const auto& [turn,outcome]:turns) {
                            const auto id=TurnKey(session,turn);
                            for (auto& result:work->results) if (result.id==id) {
                                result.outcome=outcome;
                                result.checked=true;
                            }
                        }
                    } catch (...) { /* Leave just this session unchanged. */ }
                }
                work->done=true;
            }).detach();
            batch_=std::move(work);
        } catch (const std::system_error&) { /* Retry on the next scheduled tick. */ }
    }
};
}
