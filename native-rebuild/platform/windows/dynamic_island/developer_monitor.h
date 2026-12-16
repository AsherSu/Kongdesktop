#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <future>
#include <string>
#include <vector>

namespace kongdesktop::dev {
enum Source : unsigned { Idea, Clion, Docker, Count };
enum class Action { Idle, Focus, Close, End, Start, Stop, Restart, Pause, Resume };
enum class Status { Loading, Ready, Offline, Failed, Busy, Done, Unavailable };
struct Item {
    std::wstring id, name, detail, ports, info, state;
    unsigned long pid = 0, owner = 0;
    std::uint64_t created = 0;
    bool hasWindow=false;
    bool Running() const { return state==L"running" || state==L"paused"; }
    bool Alert() const { return state==L"dead" || state==L"restarting" ||
        info.find(L"(unhealthy)")!=std::wstring::npos || (state==L"exited" && info.find(L"Exited (0)")==std::wstring::npos); }
    std::vector<Action> Actions() const;
};
struct Feed {
    bool enabled=false;
    Status status=Status::Loading;
    std::vector<Item> items;
};
using Feeds=std::array<Feed,Count>;
using Callback=std::function<void(Source,const Item&,Action)>;
using Switches=std::array<bool,Count>;
std::wstring JavaMain(const std::vector<std::wstring>& args);
bool ParseContainers(const std::string& body,Feed& out);
std::size_t RunningCount(Source source,const Feed& feed);
class Monitor {
public:
    Feeds feeds;
    bool Configure(Switches enabled);
    bool Poll();
    bool Request(Source source,const Item& item,Action action);
private:
    struct Job {
        std::future<Feed> work;
        std::uint64_t due=0;
        bool discard=false,command=false;
    };
    std::array<Job,Count> jobs;
};
}
