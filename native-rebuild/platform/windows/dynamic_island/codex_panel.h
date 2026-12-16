#pragma once
#include "core/dynamic_island/codex_activity.h"
#include "platform/windows/widget_ui/text_fit.h"
#include <cmath>
#include <vector>

namespace kongdesktop::platform::windows {
// Draw and hit-test in the same logical coordinates as the island springs.
struct CodexPanel {
    using Task = codex::Task;
    using Event = codex::Event;
    using Align = WidgetTextAlign;
    using Weight = WidgetTextWeight;
    enum HitId { Open = 4500, Fold, Launch, Later, Read, List, Previous, Next, Row, Last = Row+2 };
    static constexpr float Width = 360, DetailHeight = 181, ListHeight = 226;
    std::shared_ptr<const WidgetBitmap> icon;
    std::vector<Task> tasks;
    std::uint64_t selected = 0, transition = 0, snapshot = 0, received = 0, errorUntil = 0;
    bool list = false, motion = true;
    size_t offset = 0;
    std::function<bool(std::uint64_t, bool)> action;

    static int Rank(const Task& t) {
        return t.state == Event::Permission ? 0 : t.unread ? 1 : t.Active() ? 2 : 3;
    }
    static unsigned Color(const Task& t) {
        if (t.state == Event::RequestFailed) return 0xff8d72;
        return t.state == Event::Permission ? 0xffbf66 : t.state == Event::Stop ? 0xc0b7ff :
               t.state == Event::Interrupt ? 0xb9baca : 0x80ccff;
    }
    static const wchar_t* Label(const Task& t, bool en) {
        if (t.unconfirmed) return t.state==Event::Permission ? (en?L"Permission · Unverified":L"等待确认 · 状态待核实")
                                                            : (en?L"Running · Unverified":L"执行中 · 状态待核实");
        if (t.state == Event::Permission) return en ? L"Permission request" : L"等待确认";
        if (t.state == Event::RequestFailed) return en ? L"Request failed" : L"请求失败";
        if (t.state == Event::Stop) return t.unread ? (en ? L"New reply" : L"有新回复") : (en ? L"Read" : L"已查看");
        if (t.state == Event::Interrupt) return en ? L"Interrupted" : L"已中断";
        return en ? L"Running" : L"执行中";
    }
    bool Active() const { return !tasks.empty() && Rank(tasks.front()) < 3; }
    // List order keeps pending requests easy to find. The compact ring tracks
    // the newest running turn, even when another turn just completed.
    const Task* RingTask() const {
        const Task* newest = nullptr;
        for (const auto& t : tasks) {
            if (t.Active() && t.state != Event::Permission && (!newest || t.start > newest->start))
                newest = &t;
        }
        return newest ? newest : Active() ? &tasks.front() : nullptr;
    }
    static float StatsHeight(const Task& t) {
        return (t.usage.session ? 52.f : 0.f)+(t.usage.HasQuota()?24.f:0.f);
    }
    float Height() const {
        const auto* t=Current();
        return list ? ListHeight : DetailHeight+(t?StatsHeight(*t):0);
    }
    const Task* Current() const {
        for (const auto& t : tasks) if (t.id == selected) return &t;
        return tasks.empty() ? nullptr : &tasks.front();
    }
    void Select(std::uint64_t id) {
        selected = id;
        transition = GetTickCount64();
        errorUntil = 0;
    }
    void Update(const std::deque<Task>& incoming, std::uint64_t now, std::uint64_t focus) {
        const auto old = Current();
        const auto oldId = old ? old->id : 0;
        const auto oldState = old ? old->state : Event::Submit;
        tasks.assign(incoming.begin(), incoming.end());
        snapshot = now;
        received = GetTickCount64();
        std::stable_sort(tasks.begin(),tasks.end(),[](const auto& a,const auto& b){return Rank(a)<Rank(b);});
        if (focus) selected = focus;
        const auto item = Current();
        if (!item || oldId != item->id || oldState != item->state) Select(item ? item->id : 0);
        if (offset >= tasks.size()) offset = 0;
    }
    bool Moving(bool detail) const {
        const auto t = detail ? Current() : RingTask();
        if (!t || !motion) return false;
        if (!detail) return t->Active() && t->state != Event::Permission;
        return !list && (t->Active() || GetTickCount64()-transition < 550);
    }
    std::wstring Duration(const Task& t) const { return t.Duration(snapshot + (GetTickCount64()-received)); }
    static WidgetRect Rect(int id,float w,const Task& item) {
        const bool unread=item.unread;
        const float actionsY=126+StatsHeight(item);
        const float gap = 7, side = 17, unit = (w-2*side-gap-(unread?gap:0))/(unread?3:2);
        switch (id) {
        case Fold: return {w-47,10,32,32};
        case List: return {w-139,11,85,30};
        case Launch: return {side,actionsY,unit,39};
        case Read: return {side+unit+gap,actionsY,unit,39};
        case Later: return {w-side-unit,actionsY,unit,39};
        case Previous: return {w-95,184,34,30};
        case Next: return {w-53,184,34,30};
        default: return {15,51+43.f*(id-Row),w-30,40};
        }
    }
    int Hit(float w,float x,float y) const {
        const auto item=Current();
        if (!item) return -1;
        for (int i=Fold;i<=Last;++i) {
            if (i!=Fold && i!=List && list!=(i>=Previous)) continue;
            if ((i==Read&&!item->unread) || (i==Previous&&!offset) ||
                (i==Next&&offset+3>=tasks.size()) || (i>=Row && offset+i-Row>=tasks.size())) continue;
            auto r=Rect(i,w,*item);
            if (x>=r.x && x<r.x+r.width && y>=r.y && y<r.y+r.height) return i;
        }
        return -1;
    }
    void Logo(WidgetCanvas& c,float x,float y,float size,float alpha) const {
        if (icon && c.ImageFrame(icon,{x,y,size,size},alpha,true)) return;
        c.Text(L">_",{x,y,size,size},size*.52f,0xffffff,alpha,true,Align::Center);
    }
    // One status ring regardless of the number of concurrent turns.
    void Ring(WidgetCanvas& c,float x,float y,float radius,float alpha,bool hot) const {
        const auto* item=RingTask();
        if (!item || alpha<.01f) return;
        const auto& task=*item;
        const float orbit=radius*(hot?.81f:.76f);
        const float half=radius*(hot?.66f:.61f);
        Logo(c,x-half,y-half,2*half,alpha);
        const auto dot=[&](float cx,float cy,float r,unsigned color,float opacity) {
            c.Ellipse({cx-r,cy-r,2*r,2*r},color,alpha*opacity);
        };
        if (!task.Active() || task.state==Event::Permission) {
            // A quiet corner badge keeps the logo clear when the turn is idle.
            const bool waiting=task.state==Event::Permission;
            const float dx=radius*.49f,dy=radius*.49f;
            const float size=radius*(waiting?.205f:.151f);
            dot(x+dx,y-dy,size+.8f,0x101027,.84f);
            dot(x+dx,y-dy,size,Color(task),1);
            if (waiting) {
                c.Line(x+dx,y-dy-size*.65f,x+dx,y-dy+size*.1f,0x412309,alpha,1.15f);
                dot(x+dx,y-dy+size*.52f,.6f,0x412309,1);
            }
            return;
        }
        // Overlapping round samples taper the stroke from violet to ice blue.
        // Freeze at two o'clock when system animations are disabled.
        const float phase=motion ? (GetTickCount64()%2000)*(.001f*3.14159265f) : 1.0472f;
        const float stroke=radius*.051f;
        constexpr int steps=64;
        for (int i=1;i<=steps;++i) {
            const float t=static_cast<float>(i)/steps;
            const float angle=phase-(1-t)*2.85f;
            const unsigned tint=(static_cast<unsigned>(146+5*t)<<16) |
                                (static_cast<unsigned>(100+109*t)<<8) | 255u;
            dot(x+orbit*std::sin(angle),y-orbit*std::cos(angle),
                stroke*(.53f+.47f*t),tint,.6f*t);
        }
        const float hx=x+orbit*std::sin(phase),hy=y-orbit*std::cos(phase);
        dot(hx,hy,stroke*1.55f,0x9bc9ff,.6f);
        dot(hx,hy,stroke*1.12f,0xe2efff,1);
    }
    static std::wstring Tokens(std::uint64_t count) {
        if (count<1000) return std::to_wstring(count);
        std::uint64_t unit=1000;
        for (const wchar_t suffix : std::wstring_view(L"KMBT")) {
            const auto tenths=(count*10+unit/2)/unit;
            if (tenths<10000 || suffix==L'T') {
                auto value=std::to_wstring(tenths/10);
                if (tenths%10) value+=L"."+std::to_wstring(tenths%10);
                return value+suffix;
            }
            unit*=1000;
        }
        return {};
    }
    static void Stats(WidgetCanvas& c,const codex::TokenUsage& u,float w,float a,bool en) {
        float y=120;
        if (u.session) {
            const auto turn=u.input+u.output;
            const auto metric=[&](int i,const wchar_t* name,const std::wstring& value) {
                const float step=(w-32)/4,x=20+i*step;
                c.Text(name,{x,y,step,16},11,0xffffff,a*.66f);
                c.Text(value,{x,y+16,step,22},15,i==0?0xc4bdff:0xffffff,a,true);
            };
            metric(0,en?L"Turn tokens":L"本轮 Token",turn?Tokens(turn):L"—");
            metric(1,en?L"Input":L"输入",turn?Tokens(u.input):L"—");
            metric(2,en?L"Output":L"输出",turn?Tokens(u.output):L"—");
            metric(3,en?L"Session":L"会话累计",Tokens(u.session));
            y+=48;
        }
        if (u.HasQuota()) {
            std::wstring text=en?L"Remaining":L"剩余额度";
            if (u.fiveHourLeft>=0) text+=(en?L"     5h  ":L"     5 小时  ")+std::to_wstring(u.fiveHourLeft)+L"%";
            if (u.weekLeft>=0) text+=(en?L"     Weekly  ":L"     每周  ")+std::to_wstring(u.weekLeft)+L"%";
            c.Text(text,{20,y,w-40,20},12,0xc4bdff,a,true);
        }
    }
    void Draw(WidgetCanvas& c,float w,float a,bool en,int hot,int down) const {
        const auto* item=Current();
        if (!item || a<.01f || w<265) return;
        const auto& t=*item;
        const auto color=Color(t);
        const auto now=GetTickCount64();
        const auto button=[&](int id,const std::wstring& label,bool primary=false) {
            auto r=Rect(id,w,t);
            const bool disabled=(id==Previous && !offset)||(id==Next && offset+3>=tasks.size());
            const float alpha=a*(disabled?.3f:1.f);
            if(id==down) {r.x+=2;r.y+=1;r.width-=4;r.height-=2;}
            c.Rounded(r,r.height/2,primary?color:0xffffff,alpha*(primary?(hot==id?.86f:1.f):(hot==id?.2f:.105f)));
            c.Text(label,r,id==Fold?16.f:id==List?12.f:13.f,primary?0x101923:0xffffff,alpha,true,Align::Center);
        };
        Logo(c,16,10,32,a);
        c.Text(L"Codex",{56,10,80,32},16,0xffffff,a,true);
        button(List,list?(en?L"Details":L"返回详情"):(en?L"Tasks ":L"任务  ")+std::to_wstring(tasks.size()));
        button(Fold,L"");
        c.Line(w-36,28,w-31,23,0xffffff,a,1.6f);
        c.Line(w-31,23,w-26,28,0xffffff,a,1.6f);
        if(list) {
            for(int i=0;i<3 && offset+i<tasks.size();++i){
                const auto& entry=tasks[offset+i];
                const auto r=Rect(Row+i,w,entry);
                const auto y=r.y;
                c.Rounded(r,12,0xffffff,a*(hot==Row+i?.18f:.08f));
                Logo(c,19,y+10,20,a);
                const auto title=entry.project.empty()?L"Codex":entry.project;
                c.Text(FitWeightedText(c,title,w-135,13,Weight::Semibold),{45,y+2,w-135,19},13,0xffffff,a,true);
                c.Text(Label(entry,en),{45,y+19,w-115,17},11,Color(entry),a);
                c.Text(Duration(entry),{w-108,y,78,40},12,0xffffff,a*.8f,true,Align::Right);
            }
            c.Text(std::to_wstring(offset/3+1)+L" / "+std::to_wstring((tasks.size()+2)/3),{24,184,100,30},12,0xffffff,a*.68f);
            button(Previous,L"‹"); button(Next,L"›");
            return;
        }
        const auto time=Duration(t);
        const auto project=t.project.empty()?(en?L"Local task":L"本地任务"):t.project;
        const float avail=std::max(1.f,w-126);
        c.Text(FitWeightedText(c,project,avail,18,Weight::Semibold),{20,51,avail,27},18,0xffffff,a,true);
        c.Text(time,{w-105,51,85,27},15,0xffffff,a*.83f,true,Align::Right);
        const bool failed=errorUntil>now;
        const auto hint=failed?(en?L"Cannot switch to Codex":L"无法切换，请先打开 Codex"):
            t.unconfirmed?Label(t,en):
            t.state==Event::Permission?(en?L"Review permissions in Codex":L"请在 Codex 中确认权限"):
            t.state==Event::RequestFailed?(en?L"Codex request failed":L"Codex 请求异常，请查看详情"):
            t.state==Event::Stop?(en?L"Reply ready":L"本轮回复已就绪"):
            t.state==Event::Interrupt?(en?L"Interrupted":L"本轮已中断"):
            (en?L"Working on your request":L"正在处理本轮请求");
        c.Text(hint,{20,77,w-(t.usage.cached && !failed ? 146.f : 40.f),21},13,failed?0xffbf66:color,a);
        const float length=w-40;
        c.Rounded({20,106,length,3},1.5f,0xffffff,a*.16f);
        if(t.Active()) {
            const float pos=motion?.5f-.5f*std::cos(static_cast<float>(now%2400)*.002618f):.5f;
            for(int i=0;i<9;++i){
                float size=length*(.34f-.028f*i);
                c.Rounded({20+(length-size)*pos,106,size,3},1.5f,color,a*(.085f+.03f*i));
            }
        } else {
            const float progress=motion?std::min(1.f,static_cast<float>(now-transition)/420.f):1.f;
            c.Rounded({20,106,length*progress,3},1.5f,color,a);
        }
        Stats(c,t.usage,w,a,en);
        if (t.usage.input && t.usage.cached && !failed) {
            const auto percent=(t.usage.cached*100+t.usage.input/2)/t.usage.input;
            c.Text((en?L"Cached ":L"缓存命中 ")+std::to_wstring(percent)+L"%",{w-134,77,114,21},
                   11,0xffffff,a*.7f,false,Align::Right);
        }
        button(Launch,t.state==Event::Permission?(en?L"Review":L"前往确认"):
            t.state==Event::Stop?(en?L"View":L"查看回复"):(en?L"Open Codex":L"返回 Codex"),true);
        if(t.unread) button(Read,en?L"Mark read":L"标为已读");
        button(Later,t.unread||t.state==Event::Permission?(en?L"Later":L"稍后查看"):(en?L"Collapse":L"收起"));
    }
};
}
