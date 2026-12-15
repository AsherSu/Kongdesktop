#pragma once

#include "platform/windows/widget_ui/widget_canvas.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <vector>

namespace kongdesktop::platform::windows {
// One entry per task source. The main island and all circles share a centered
// layered window, but the gaps are transparent and never receive a click.
struct TaskCircle {
    int hit;
    std::function<void(WidgetCanvas&,float,float,float,float,bool)> draw;
};
struct TaskCircleLayout {
    static constexpr float Gap = 6;
    float groupWidth, mainWidth, radius, step, y;
    size_t circleCount;
    static float Extra(float height, size_t count) {
        return (height+Gap)*static_cast<float>(count);
    }
    TaskCircleLayout(float width,float height,size_t count) : groupWidth(width), circleCount(count) {
        // As the island expands the circles shrink into its right edge.
        const float scale=std::clamp((62.f-height)/24.f,0.f,1.f);
        const float diameter=std::min(height,38.f)*scale;
        step=diameter+Gap*scale;
        radius=diameter*.5f;
        mainWidth=std::max(1.f,width-step*static_cast<float>(count));
        y=height*.5f;
    }
    float Center(size_t i) const { return mainWidth+step*static_cast<float>(i+1)-radius; }
    // Static frames and animation samples share the same group bounds. Keep
    // the panel count stable while a circle shrinks into the expanded island.
    template<class FrameType>
    void SetLenses(FrameType& frame,float scale) const {
        frame.lensWidth=groupWidth*scale;
        frame.lensHeight=2*y*scale;
        frame.panelCount=0;
        if (!circleCount) return;
        frame.panels[frame.panelCount++]={0,0,mainWidth*scale,frame.lensHeight,frame.cornerRadius};
        const float r=radius>=2 ? radius*scale : 0.f;
        for (size_t i=0;i<circleCount && frame.panelCount<std::size(frame.panels);++i)
            frame.panels[frame.panelCount++]={Center(i)*scale-r,y*scale-r,2*r,2*r,r};
    }
    int Hit(float x,float atY,const std::vector<TaskCircle>& circles) const {
        if (radius<10.f) return -1;
        for(size_t i=0;i<circles.size();++i)
            if (std::hypot(x-Center(i),atY-y)<=radius) return circles[i].hit;
        return -1;
    }
    template<class PaintBackground>
    void Draw(WidgetCanvas& c,const std::vector<TaskCircle>& circles,float contentAlpha,int hot,PaintBackground background) const {
        if (radius<2) return;
        for(size_t i=0;i<circles.size();++i) {
            const float x=Center(i),d=radius*2;
            background(WidgetRect{x-radius,y-radius,d,d},radius);
            if (radius>=8 && contentAlpha>=.01f) circles[i].draw(c,x,y,radius,contentAlpha,hot==circles[i].hit);
        }
    }
};
}
