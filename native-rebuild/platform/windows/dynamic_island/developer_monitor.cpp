#include "developer_monitor.h"
#include "platform/windows/text_util.h"
#include "vendor/nlohmann/json.hpp"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <winternl.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>

namespace kongdesktop::dev {
namespace fs=std::filesystem;

std::vector<Action> Item::Actions() const {
    if (pid && hasWindow) return {Action::Focus,Action::Close,Action::End};
    if (pid) return {Action::Focus,Action::End};
    if (state==L"running") return {Action::Pause,Action::Restart,Action::Stop};
    if (state==L"paused") return {Action::Resume};
    if (state==L"created" || state==L"exited") return {Action::Start};
    if (state==L"restarting") return {Action::Stop};
    return {};
}

std::wstring JavaMain(const std::vector<std::wstring>& args) {
    static const std::set<std::wstring> options={L"-cp",L"-classpath",L"--class-path",L"--module-path",L"-p",
        L"--add-opens",L"--add-exports",L"--add-reads",L"--patch-module",L"--add-modules",L"--limit-modules"};
    for (size_t i=1;i<args.size();++i) {
        auto& arg=args[i];
        if (options.count(arg)) { ++i; continue; }
        if (arg==L"-jar" && i+1<args.size()) return fs::path(args[i+1]).filename().wstring();
        if (arg.empty() || arg.front()==L'-' || arg.front()==L'@') continue;
        for (auto prefix : {L"org.jetbrains.",L"com.intellij.",L"org.gradle.",L"worker.org.gradle.",
                L"org.codehaus.plexus.",L"org.apache.maven.",L"org.jetbrains.kotlin.",L"sun.tools."})
            if (arg.rfind(prefix,0)==0) return {};
        return arg;
    }
    return {};
}

namespace {
struct Handle {
    HANDLE h;
    explicit Handle(HANDLE value):h(value){}
    Handle(const Handle&)=delete;
    ~Handle(){if (h && h!=INVALID_HANDLE_VALUE) CloseHandle(h);}
};
std::uint64_t FileTicks(FILETIME time) {
    return (static_cast<std::uint64_t>(time.dwHighDateTime)<<32)|time.dwLowDateTime;
}
std::uint64_t Created(HANDLE h) {
    FILETIME start{},end{},kernel{},user{};
    return GetProcessTimes(h,&start,&end,&kernel,&user)?FileTicks(start):0;
}
std::wstring JavaName(HANDLE h) {
    // ProcessCommandLineInformation. Keep only the entry point, never VM options or arguments.
    using Query=NTSTATUS(NTAPI*)(HANDLE,ULONG,PVOID,ULONG,PULONG);
    const auto address=GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtQueryInformationProcess");
    Query query{};
    std::memcpy(&query,&address,sizeof(query));
    if (!query) return {};
    std::vector<unsigned char> buffer(66000);
    if (query(h,60,buffer.data(),static_cast<ULONG>(buffer.size()),nullptr)<0) return {};
    auto line=reinterpret_cast<const UNICODE_STRING*>(buffer.data());
    if (!line->Buffer || !line->Length) return {};
    std::wstring value(line->Buffer,line->Length/sizeof(wchar_t));
    int count=0;
    auto argv=CommandLineToArgvW(value.c_str(),&count);
    if (!argv) return {};
    std::vector<std::wstring> args(argv,argv+count);
    LocalFree(argv);
    return JavaMain(args);
}
bool CMakeProgram(const fs::path& path) {
    auto folder=path.parent_path();
    for (int i=0;i<5 && folder.has_relative_path();++i,folder=folder.parent_path()) {
        if (folder.filename().wstring().rfind(L"cmake-build-",0)==0 ||
            GetFileAttributesW((folder/L"CMakeCache.txt").c_str())!=INVALID_FILE_ATTRIBUTES) return true;
    }
    return false;
}
std::wstring Ports(DWORD pid) {
    std::set<unsigned> ports;
    for (auto family : {AF_INET,AF_INET6}) {
        DWORD bytes=0;
        GetExtendedTcpTable(nullptr,&bytes,FALSE,family,TCP_TABLE_OWNER_PID_LISTENER,0);
        if (!bytes || bytes>4194304) continue;
        std::vector<unsigned char> buffer(bytes);
        if (GetExtendedTcpTable(buffer.data(),&bytes,FALSE,family,TCP_TABLE_OWNER_PID_LISTENER,0)!=NO_ERROR) continue;
        auto collect=[&](auto table){
            for (DWORD i=0;i<table->dwNumEntries;++i) {
                const auto& row=table->table[i];
                if (row.dwOwningPid==pid) ports.insert(ntohs(static_cast<u_short>(row.dwLocalPort)));
            }
        };
        if (family==AF_INET) collect(reinterpret_cast<MIB_TCPTABLE_OWNER_PID*>(buffer.data()));
        else collect(reinterpret_cast<MIB_TCP6TABLE_OWNER_PID*>(buffer.data()));
    }
    std::wstring result;
    for (auto port:ports) result+=(result.empty()?L"":L" · ")+std::to_wstring(port);
    return result;
}
HWND MainWindow(DWORD pid);
Feed Projects(Source source) {
    Feed out{true,Status::Unavailable,{}};
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));
    PROCESSENTRY32W entry{};
    entry.dwSize=sizeof(entry);
    if (!Process32FirstW(snapshot.h,&entry)) return out;
    std::map<DWORD,PROCESSENTRY32W> tree;
    do {tree[entry.th32ProcessID]=entry;} while (Process32NextW(snapshot.h,&entry));
    DWORD session=0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(),&session)) return out;
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    out.status=Status::Ready;
    const auto ide=source==Idea?L"idea64.exe":L"clion64.exe";
    for (const auto& pair:tree) {
        const auto& proc=pair.second;
        const DWORD pid=proc.th32ProcessID;
        if (!pid || pid==GetCurrentProcessId() || !_wcsicmp(proc.szExeFile,ide)) continue;
        if (source==Idea && _wcsicmp(proc.szExeFile,L"java.exe") && _wcsicmp(proc.szExeFile,L"javaw.exe")) continue;
        DWORD parent=proc.th32ParentProcessID;
        // Only follow known launchers. A terminal or application subtree is not an IDE run.
        for (int depth=0;depth<5 && tree.count(parent);++depth) {
            auto& ancestor=tree.at(parent);
            if (!_wcsicmp(ancestor.szExeFile,ide)) break;
            const std::wstring name=ancestor.szExeFile;
            if (name!=L"runnerw.exe" && name!=L"runnerw64.exe" && name!=L"gdb.exe" &&
                name!=L"lldb.exe" && name!=L"lldb-server.exe" && name!=L"LLDBFrontend.exe" &&
                name!=L"elevator.exe" && name!=L"JetBrains.Debugger.Worker.exe") break;
            parent=ancestor.th32ParentProcessID;
        }
        DWORD childSession=0;
        if (!tree.count(parent) || _wcsicmp(tree.at(parent).szExeFile,ide) ||
            !ProcessIdToSessionId(pid,&childSession) || childSession!=session) continue;
        Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid));
        Handle owner(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,parent));
        Item item;
        item.pid=pid; item.owner=parent; item.created=Created(process.h);
        const auto ownerTime=Created(owner.h);
        if (!item.created || !ownerTime || item.created<ownerTime) continue;
        if (source==Idea) {
            item.detail=JavaName(process.h);
            if (item.detail.empty()) continue;
            item.name=item.detail.substr(item.detail.find_last_of(L"./")+1);
            if (item.detail.size()>=4 && item.detail.substr(item.detail.size()-4)==L".jar") item.name=item.detail;
        } else {
            wchar_t path[2048]{};
            DWORD length=static_cast<DWORD>(std::size(path));
            if (!QueryFullProcessImageNameW(process.h,0,path,&length) || !CMakeProgram(path)) continue;
            item.name=fs::path(path).filename().wstring();
            item.detail=fs::path(path).parent_path().wstring();
        }
        item.id=std::to_wstring(pid)+L"-"+std::to_wstring(item.created);
        item.state=L"running";
        item.hasWindow=MainWindow(pid)!=nullptr;
        item.ports=Ports(pid);
        const auto seconds=(std::max(FileTicks(now),item.created)-item.created)/10000000;
        item.info=L"PID "+std::to_wstring(pid)+L"  ·  "+std::to_wstring(seconds/60)+L"m "+std::to_wstring(seconds%60)+L"s";
        PROCESS_MEMORY_COUNTERS memory{};
        if (GetProcessMemoryInfo(process.h,&memory,sizeof(memory)))
            item.info+=L"  ·  "+std::to_wstring(memory.WorkingSetSize/1048576)+L" MB";
        out.items.push_back(std::move(item));
    }
    return out;
}
HWND MainWindow(DWORD pid) {
    struct Search { DWORD pid; HWND found; } search{pid,nullptr};
    EnumWindows([](HWND window,LPARAM data)->BOOL {
        auto& target=*reinterpret_cast<Search*>(data);
        DWORD id=0;
        GetWindowThreadProcessId(window,&id);
        if (id!=target.pid || !IsWindowVisible(window) || GetWindow(window,GW_OWNER)) return TRUE;
        target.found=window;
        return FALSE;
    },reinterpret_cast<LPARAM>(&search));
    return search.found;
}
bool ProjectAction(const Item& item,Action action) {
    if (!item.pid || item.pid==GetCurrentProcessId()) return false;
    Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | (action==Action::End?(PROCESS_TERMINATE|SYNCHRONIZE):0),FALSE,item.pid));
    if (!process.h || Created(process.h)!=item.created) return false;
    if (action==Action::End) {
        if (!TerminateProcess(process.h,1)) return false;
        WaitForSingleObject(process.h,1000);
        return true;
    }
    if (action==Action::Close) {
        const auto window=MainWindow(item.pid);
        return window && PostMessageW(window,WM_CLOSE,0,0);
    }
    Handle ide(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,item.owner));
    const auto ideStarted=Created(ide.h);
    if (!ideStarted || ideStarted>item.created) return false;
    const auto window=MainWindow(item.owner);
    if (!window || action!=Action::Focus) return false;
    if (IsIconic(window)) ShowWindowAsync(window,SW_RESTORE);
    return SetForegroundWindow(window) || GetForegroundWindow()==window;
}

// Use HTTP/1.0 with connection close for an unchunked response. Never follow
// DOCKER_HOST, remote contexts or redirects. Bound time and response size.
bool Engine(const std::string& path,bool post,std::string& body) {
    Handle pipe(CreateFileW(LR"(\\.\pipe\docker_engine)",GENERIC_READ|GENERIC_WRITE,0,nullptr,
        OPEN_EXISTING,FILE_FLAG_OVERLAPPED|SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,nullptr));
    if (pipe.h==INVALID_HANDLE_VALUE) return false;
    Handle event(CreateEventW(nullptr,TRUE,FALSE,nullptr));
    if (!event.h) return false;
    auto deadline=GetTickCount64()+(post?15000:2200);
    auto transfer=[&](bool write,char* data,DWORD length,DWORD& bytes) {
        OVERLAPPED op{};
        op.hEvent=event.h;
        ResetEvent(event.h);
        if (write?WriteFile(pipe.h,data,length,&bytes,&op):ReadFile(pipe.h,data,length,&bytes,&op)) return true;
        if (GetLastError()!=ERROR_IO_PENDING) return false;
        const auto now=GetTickCount64();
        if (now>=deadline || WaitForSingleObject(event.h,static_cast<DWORD>(deadline-now))!=WAIT_OBJECT_0) {
            CancelIoEx(pipe.h,&op);
            GetOverlappedResult(pipe.h,&op,&bytes,TRUE);
            SetLastError(ERROR_TIMEOUT);
            return false;
        }
        return GetOverlappedResult(pipe.h,&op,&bytes,FALSE)!=FALSE;
    };
    std::string request=(post?"POST ":"GET ")+path+" HTTP/1.0\r\nHost: localhost\r\nConnection: close\r\nContent-Length: 0\r\n\r\n";
    DWORD count=0;
    if (!transfer(true,request.data(),static_cast<DWORD>(request.size()),count) || count!=request.size()) return false;
    std::string response;
    char chunk[8192];
    while (response.size()<4*1024*1024 && GetTickCount64()<deadline) {
        if (!transfer(false,chunk,sizeof(chunk),count)) {
            if (GetLastError()!=ERROR_BROKEN_PIPE) return false;
            break;
        }
        if (!count) break;
        response.append(chunk,count);
    }
    const auto end=response.find("\r\n\r\n");
    if (end==std::string::npos || response.substr(9,3)!=(post?"204":"200")) return false;
    body=response.substr(end+4);
    return true;
}
bool ValidId(const std::wstring& id) {
    return id.size()==64 && id.find_first_not_of(L"0123456789abcdef")==std::wstring::npos;
}
bool ContainerAction(const Item& item,Action action) {
    if (!ValidId(item.id)) return false;
    std::string verb,ignored;
    switch(action) {
    case Action::Start: verb="start"; break;
    case Action::Stop: verb="stop?t=10"; break;
    case Action::Restart: verb="restart?t=10"; break;
    case Action::Pause: verb="pause"; break;
    case Action::Resume: verb="unpause"; break;
    default:return false;
    }
    return Engine("/containers/"+text::Utf8(item.id)+"/"+verb,true,ignored);
}
Feed Scan(Source source) {
    if (source!=Docker) return Projects(source);
    Feed out{true,Status::Offline,{}};
    std::string body;
    if (Engine("/containers/json?all=1",false,body))
        out.status=ParseContainers(body,out)?Status::Ready:Status::Unavailable;
    return out;
}
}
bool ParseContainers(const std::string& body,Feed& out) {
    const auto json=nlohmann::json::parse(body,nullptr,false);
    if (!json.is_array()) return false;
    std::vector<Item> items;
    try {
        for (const auto& row:json) {
            Item item;
            item.id=text::Wide(row.at("Id").get<std::string>());
            if (!ValidId(item.id)) return false;
            const auto& names=row.at("Names");
            item.name=names.empty()?item.id.substr(0,12):text::Wide(names.at(0).get<std::string>());
            if (!item.name.empty() && item.name.front()==L'/') item.name.erase(0,1);
            item.state=text::Wide(row.at("State").get<std::string>());
            item.info=text::Wide(row.at("Status").get<std::string>());
            item.detail=text::Wide(row.at("Image").get<std::string>());
            std::set<std::wstring> ports;
            if (row.contains("Ports")) for (const auto& p:row.at("Ports")) {
                auto port=std::to_wstring(p.at("PrivatePort").get<unsigned>())+L"/"+text::Wide(p.value("Type","tcp"));
                if (p.contains("PublicPort")) port=std::to_wstring(p.at("PublicPort").get<unsigned>())+L" → "+port;
                if (ports.insert(port).second) item.ports+=(item.ports.empty()?L"":L" · ")+port;
            }
            items.push_back(std::move(item));
        }
    } catch (const nlohmann::json::exception&) { return false; }
    std::sort(items.begin(),items.end(),[](const Item& a,const Item& b){
        const bool aRunning=a.state==L"running", bRunning=b.state==L"running";
        if (aRunning!=bRunning) return aRunning;
        if (a.Alert()!=b.Alert()) return a.Alert();
        return a.Running()!=b.Running()?a.Running():a.name<b.name;
    });
    out.items=std::move(items);
    return true;
}
std::size_t RunningCount(Source source,const Feed& feed) {
    return static_cast<std::size_t>(std::count_if(feed.items.begin(),feed.items.end(),[source](const Item& item) {
        return source==Docker ? item.state==L"running" : item.Running();
    }));
}
bool Monitor::Configure(Switches enabled) {
    bool changed=false;
    for (size_t i=0;i<Count;++i) if (feeds[i].enabled!=enabled[i]) {
        feeds[i]={enabled[i],Status::Loading,{}};
        jobs[i].discard=true;
        jobs[i].due=0;
        changed=true;
    }
    return changed;
}
bool Monitor::Poll() {
    bool changed=false;
    auto now=GetTickCount64();
    for (size_t i=0;i<Count;++i) {
        auto& job=jobs[i];
        auto& feed=feeds[i];
        if (!feed.enabled) continue;
        if (job.work.valid()) {
            if (job.work.wait_for(std::chrono::seconds(0))!=std::future_status::ready) continue;
            Feed next;
            try { next=job.work.get(); } catch (...) { next={true,Status::Unavailable,{}}; }
            if (!job.discard) {
                feed=std::move(next);
                changed=true;
                job.due=now+(job.command?4500:i==Docker?4000:2300);
            }
        }
        if (now>=job.due) {
            job.discard=job.command=false;
            job.work=std::async(std::launch::async,[source=static_cast<Source>(i)]{return Scan(source);});
        }
    }
    return changed;
}
bool Monitor::Request(Source source,const Item& item,Action action) {
    auto& feed=feeds.at(source);
    auto& job=jobs.at(source);
    if (!feed.enabled || feed.status==Status::Busy) return false;
    auto found=std::find_if(feed.items.begin(),feed.items.end(),[&](const Item& t){
        return t.id==item.id && t.state==item.state;
    });
    if (found==feed.items.end()) return false;
    const auto allowed=found->Actions();
    if (std::find(allowed.begin(),allowed.end(),action)==allowed.end()) return false;
    if (action==Action::Focus) {
        const bool ok=ProjectAction(*found,action);
        if (!ok) feed.status=Status::Failed;
        return ok;
    }
    // Let an already-running read finish off the UI thread, then verify the
    // selected instance is still in the same state before sending the request.
    auto refresh=std::move(job.work);
    job.command=true;
    job.discard=false;
    feed.status=Status::Busy;
    job.work=std::async(std::launch::async,[source,target=*found,action,refresh=std::move(refresh)]() mutable {
        if (refresh.valid()) {
            auto current=refresh.get();
            if (std::none_of(current.items.begin(),current.items.end(),[&](auto& it) {
                return it.id==target.id && it.state==target.state;
            })) {
                current.status=Status::Failed;
                return current;
            }
        }
        bool ok=source==Docker?ContainerAction(target,action):ProjectAction(target,action);
        auto result=Scan(source);
        if (result.status==Status::Ready) result.status=ok?Status::Done:Status::Failed;
        return result;
    });
    return true;
}
}
