#pragma once
#include "Host.h"
namespace sounce::ui {
using juce::String;
using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
using juce::Component;
using juce::Justification;
using juce::Font;
using juce::MouseEvent;
using juce::PopupMenu;
using Rect = Rectangle<int>;
using Fn = std::function<void()>;
using Value = std::function<float()>;
using Setter = std::function<void(float)>;
inline const Colour bg{0xff1c1d20}, plate{0xff292b2e}, black{0xff101214}, white{0xffe8e8e1},
    dim{0xffa8abad}, amber{0xfff5b04e}, cyan{0xff81d6d4}, red{0xfff56a5e}, oled{0xffd6e6ed};
void text(Graphics&,Rect,const String&,float=13,Colour=white,int=Justification::centred,bool bold=false,bool mono=false);
void led(Graphics&,int x,int y,Colour,bool active=true,float size=6);
void gradient(Graphics&,Rect,Colour a,Colour b,float radius=0);
void screw(Graphics&,int x,int y);
void recessed(Graphics&,Rect);
void meters(Graphics&,Rect,Meter);
String db(float);
String valueText(const Param&,float);
Track* byId(Host&,int);
bool canRoute(const Project&,int source,int destination);
void menu(Component&,PopupMenu&,std::function<void(int)>);
void change(Host&,Fn);

struct Key : juce::Button {
    enum Icon { None, Start, Pause, Stop, Rec, Power, Undo, Redo, Left, Right, Add };
    Colour accent=amber;
    Icon icon=None;
    bool active=false;
    explicit Key(const String& label="");
    void bind(Component&,String,Fn,String tooltip="",Colour light=amber,Icon symbol=None);
    void latch(bool state);
    void paintButton(Graphics&,bool,bool) override;
};

struct Dial : Component, juce::SettableTooltipClient {
    Host* host=nullptr;
    Param param;
    Value read;
    Setter write;
    float dragStart=0;
    bool editing=false, fader=false, tiny=false, automation=false;
    Colour accent=amber;
    void bind(Component&,Host&,Param,Value,Setter,Colour light=amber);
    float norm() const;
    void apply(float newValue,bool begin);
    void mouseDown(const MouseEvent&) override;
    void mouseDrag(const MouseEvent&) override;
    void mouseUp(const MouseEvent&) override;
    void mouseDoubleClick(const MouseEvent&) override;
    void mouseWheelMove(const MouseEvent&,const juce::MouseWheelDetails&) override;
    void mouseEnter(const MouseEvent&) override;
    void mouseExit(const MouseEvent&) override;
    void describe();
    void paint(Graphics&) override;
};
inline Param gainParam(String name="LEVEL"){return {name,"dB","Drag up for more gain. Double-click to return to unity.",0,2,1};}
inline Param panParam(){return {"PAN","pan","Balance the stereo pair. Double-click to centre.",-1,1,0};}
}
