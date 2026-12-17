#pragma once
#include "developer_monitor.h"
#include "platform/windows/widget_ui/text_fit.h"
#include <algorithm>

namespace kongdesktop::platform::windows {
struct DeveloperPanel {
    using Action=dev::Action;
    using Status=dev::Status;
    using Align=WidgetTextAlign;
    enum HitId { Open=4600, Fold=4603, Back, Prev, Next, Row, Button=Row+3, Last=Button+2 };
    static constexpr float Width=360, Height=226;
    static bool Circle(int hit) { return hit>=Open && hit<Fold; }
    dev::Feeds feeds;
    dev::Callback callback;
    dev::Source source=dev::Idea;
    size_t offset=0;
    std::wstring selected;
    Action pending=Action::Idle;
    const dev::Feed& Current() const { return feeds[source]; }
    const dev::Item* Detail() const {
        for (auto& item:Current().items) if (selected==item.id) return &item;
        return nullptr;
    }
    void Reset() { selected.clear(); pending=Action::Idle; }
    void Select(dev::Source value) { source=value; offset=0; Reset(); }
    void Update(const dev::Feeds& next) {
        auto old=Detail();
        auto state=old?old->state:L"";
        feeds=next;
        auto now=Detail();
        if (!now) Reset();
        else if (now->state!=state || Current().status==Status::Busy) pending=Action::Idle;
        if (offset>=Current().items.size()) offset=0;
    }
    static unsigned Tint(const dev::Item& item) {
        if (item.Alert()) return 0xff897e;
        if (item.state==L"paused") return 0xffc56a;
        return item.Running()?0x68e7bc:0xa4a9b5;
    }
    static const wchar_t* Label(Action action,bool en) {
        switch(action) {
        case Action::Focus:return en?L"Open IDE":L"返回 IDE";
        case Action::Close:return en?L"Close":L"关闭窗口";
        case Action::End:return en?L"Force quit":L"强制结束";
        case Action::Pause:return en?L"Pause":L"暂停";
        case Action::Resume:return en?L"Resume":L"恢复";
        case Action::Start:return en?L"Start":L"启动";
        case Action::Stop:return en?L"Stop":L"停止";
        case Action::Restart:return en?L"Restart":L"重启";
        default:return L"";
        }
    }
    static std::wstring State(const dev::Item& item,bool en) {
        if (item.info.find(L"(unhealthy)")!=std::wstring::npos) return en?L"Unhealthy":L"不健康";
        if (item.state==L"paused") return en?L"Paused":L"已暂停";
        if (item.state==L"running") return en?L"Running":L"运行中";
        if (item.state==L"restarting") return en?L"Restarting":L"重启中";
        if (item.Alert()) return en?L"Failed":L"异常退出";
        if (item.state==L"exited" || item.state==L"created") return en?L"Stopped":L"未运行";
        return item.state;
    }
    std::array<std::shared_ptr<const WidgetBitmap>,dev::Count> icons;
    void Mark(WidgetCanvas& c,dev::Source kind,float x,float y,float r,float a) const {
        const WidgetRect rect{x-r,y-r,2*r,2*r};
        if (icons[kind] && c.ImageFrame(icons[kind],rect,a,true)) return;
        c.Text(kind==dev::Idea?L"IJ":kind==dev::Clion?L"CL":L"D",rect,r,0xffffff,a,true,Align::Center);
    }
    static std::wstring BadgeText(dev::Source kind,size_t count,bool alert) {
        if (kind==dev::Docker) return count>99?L"99+":std::to_wstring(count);
        return alert?L"!":count>9?L"+":std::to_wstring(count);
    }
    void Ring(WidgetCanvas& c,dev::Source kind,float x,float y,float r,float a,bool hot) const {
        const auto& feed=feeds[kind];
        const auto count=dev::RunningCount(kind,feed);
        bool alert=feed.status==Status::Failed || feed.status==Status::Unavailable ||
            std::any_of(feed.items.begin(),feed.items.end(),[](auto& t){return t.Alert();});
        Mark(c,kind,x,y,r*(hot?.76f:.68f),a);
        const auto color=alert?0xff8775u:feed.status==Status::Busy?0xffc973u:count?0x6bf3c0u:0x9da8bbu;
        const auto text=BadgeText(kind,count,alert);
        const float d=r*.72f, width=d*(1.f+.45f*static_cast<float>(text.size()-1));
        const WidgetRect badge{x+r*.85f-width,y-r*.89f,width,d};
        c.Rounded({badge.x-1,badge.y-1,width+2,d+2},d*.5f+1,0x0f1521,a);
        c.Rounded(badge,d*.5f,color,a);
        c.Text(text,badge,d*.8f,0x091425,a,true,Align::Center);
    }
    WidgetRect Rect(int id,float w) const {
        switch(id) {
        case Fold:return {w-47,10,32,32};
        case Back:return {w-118,11,64,30};
        case Prev:return {w-95,184,34,30};
        case Next:return {w-53,184,34,30};
        default:break;
        }
        if (id<Button) return {15,51+43.f*(id-Row),w-30,40};
        auto item=Detail();
        auto n=pending!=Action::Idle?2.f:item?static_cast<float>(item->Actions().size()):1.f;
        float width=(w-27)/std::max(1.f,n)-7;
        return {17+(id-Button)*(width+7),173,width,37};
    }
    bool Enabled(int id) const {
        if (id==Fold) return true;
        if (auto item=Detail()) {
            if (id==Back) return true;
            if (id<Button || Current().status==Status::Busy) return false;
            return id-Button<(pending!=Action::Idle?2:static_cast<int>(item->Actions().size()));
        }
        if (id==Prev) return offset>=3;
        if (id==Next) return offset+3<Current().items.size();
        return id>=Row && id<Button && offset+id-Row<Current().items.size();
    }
    int Hit(float w,float x,float y) const {
        for(int id=Fold;id<=Last;++id) if (Enabled(id)) {
            auto r=Rect(id,w);
            if (x>=r.x && x<r.x+r.width && y>=r.y && y<r.y+r.height) return id;
        }
        return -1;
    }
    void Click(int id) {
        if (!Enabled(id)) return;
        if (id==Back) Reset();
        else if (id==Prev) offset-=3;
        else if (id==Next) offset+=3;
        else if (id>=Row && id<Button) selected=Current().items[offset+id-Row].id;
        else if (id>=Button && id<=Last) {
            const auto item=*Detail();
            auto action=pending;
            if (action!=Action::Idle) {
                pending=Action::Idle;
                if (id==Button) return;
            } else {
                action=item.Actions().at(id-Button);
                if (action!=Action::Focus) { pending=action; return; }
            }
            if (callback) { auto invoke=callback; invoke(source,item,action); }
        }
    }
    void Draw(WidgetCanvas& c,float w,float a,bool en,int hot,int down) const {
        if (a<.01f || w<265) return;
        const auto& feed=Current();
        const auto& items=feed.items;
        auto title=source==dev::Idea?L"IntelliJ IDEA":source==dev::Clion?L"CLion":L"Docker";
        auto button=[&](int id,const std::wstring& name,unsigned color=0xffffff) {
            auto r=Rect(id,w);
            float opacity=a*(Enabled(id)?1.f:.32f);
            c.Rounded(r,r.height/2,color,opacity*(down==id?.34f:hot==id?.24f:.12f));
            c.Text(name,r,13,color,opacity,true,Align::Center);
        };
        auto line=[&](const std::wstring& value,float x,float y,float width,float size,unsigned color,bool bold=false) {
            auto text=FitWeightedText(c,value,width,size,bold?WidgetTextWeight::Semibold:WidgetTextWeight::Normal);
            c.Text(text,{x,y,width,size+6},size,color,a,bold);
        };
        Mark(c,source,31,26,14,a);
        c.Text(title,{54,10,w-172,32},16,0xffffff,a,true);
        button(Fold,L"");
        c.Line(w-36,28,w-31,23,0xffffff,a,1.6f);
        c.Line(w-31,23,w-26,28,0xffffff,a,1.6f);
        const auto msg=feed.status==Status::Busy?(en?L"Working…":L"正在操作…"):
            feed.status==Status::Failed?(en?L"Failed · check target":L"操作失败，请检查目标"):
            feed.status==Status::Done?(en?L"Request sent":L"操作已发送"):L"";
        if (auto item=Detail()) {
            button(Back,en?L"List":L"列表");
            line(item->name,19,51,w-129,16,0xffffff,true);
            c.Text(State(*item,en),{w-108,51,88,22},12,Tint(*item),a,true,Align::Right);
            line(item->info,19,78,w-38,13,0xcdd5e2);
            line((source==dev::Docker?item->id.substr(0,12)+L"   ":L"")+item->detail,19,101,w-38,12,0xb4bfce);
            const bool confirm=pending!=Action::Idle;
            auto hint=confirm?(pending==Action::End?(en?L"Unsaved data will be lost":L"未保存的数据可能丢失"):
                (en?L"Confirm action on this instance":L"请确认操作当前实例")):msg;
            if (*hint) line(hint,19,132,w-38,13,0xffc579);
            else line((en?L"Ports   ":L"端口   ")+(item->ports.empty()?L"—":item->ports),19,132,w-38,13,0x91cdff);
            if (confirm) {
                button(Button,en?L"Cancel":L"取消");
                button(Button+1,(en?L"Confirm ":L"确认")+std::wstring(Label(pending,en)),0xff9782);
            } else {
                int index=Button;
                for (auto action:item->Actions())
                    button(index++,Label(action,en),action==Action::End || action==Action::Stop?0xff9782u:0x94d9ffu);
            }
            return;
        }
        if (items.empty()) {
            auto empty=feed.status==Status::Offline?(en?L"Local Docker engine unavailable":L"本机 Docker 引擎不可用"):
                feed.status==Status::Unavailable?(en?L"Unable to read status":L"暂时无法读取状态"):
                feed.status==Status::Loading?(en?L"Checking…":L"正在检查…"):
                source==dev::Docker?(en?L"No containers":L"暂无容器"):(en?L"No local runs detected":L"未识别到正在运行的本机项目");
            c.Text(empty,{16,94,w-32,30},14,0xc3cfde,a,true,Align::Center);
            c.Text(msg,{16,127,w-32,24},12,0xffc579,a,false,Align::Center);
            return;
        }
        for (int i=0;i<3 && offset+i<items.size();++i) {
            auto& item=items[offset+i];
            auto r=Rect(Row+i,w);
            c.Rounded(r,12,0xffffff,a*(hot==Row+i?.17f:.075f));
            c.Ellipse({25,r.y+16,7,7},Tint(item),a);
            line(item.name,41,r.y+2,w-151,13,0xffffff,true);
            line(source==dev::Docker?(item.ports.empty()?item.detail:item.ports):item.info,41,r.y+20,w-75,11,0xb4bfce);
            c.Text(State(item,en),{w-110,r.y+2,83,19},11,Tint(item),a,true,Align::Right);
        }
        line(*msg?msg:std::to_wstring(offset/3+1)+L" / "+std::to_wstring((items.size()+2)/3),23,190,w-123,12,0xc3cfde);
        button(Prev,L"‹");button(Next,L"›");
    }
};
}
