#include "Hardware.h"
namespace sounce::ui {
void text(Graphics& g,Rect r,const String& s,float size,Colour c,int alignment,bool bold,bool mono) {
    if(r.isEmpty())return;
    auto font=juce::FontOptions(size,bold?Font::bold:Font::plain);
    if(mono) font=font.withName(Font::getDefaultMonospacedFontName());
    g.setFont(Font(font));g.setColour(c);
    g.drawFittedText(s,r,Justification(alignment),1,.83f);
}
void gradient(Graphics& g,Rect r,Colour a,Colour b,float radius) {
    g.setGradientFill(juce::ColourGradient(a,0,(float)r.getY(),b,0,(float)r.getBottom(),false));
    if(radius>0)g.fillRoundedRectangle(r.toFloat(),radius);else g.fillRect(r);
}
void led(Graphics& g,int x,int y,Colour c,bool active,float size) {
    float a=(float)x,b=(float)y;
    if(active){
        g.setGradientFill(juce::ColourGradient(c.withAlpha(.45f),a,b,c.withAlpha(0.f),a+size*1.7f,b,true));
        g.fillEllipse(a-size*1.7f,b-size*1.7f,size*3.4f,size*3.4f);
    }
    g.setColour(black);g.fillEllipse(a-size*.5f-1,b-size*.5f-1,size+2,size+2);
    g.setColour(active?c:Colour(0xff424447));g.fillEllipse(a-size*.5f,b-size*.5f,size,size);
    g.setColour(white.withAlpha(active?.72f:.17f));g.fillEllipse(a-size*.25f,b-size*.36f,size*.48f,size*.35f);
}
void screw(Graphics& g,int x,int y){
    g.setColour(Colour(0xff505054));g.fillEllipse(x-6.f,y-5.f,12,12);
    g.setColour(black);g.fillEllipse(x-6.f,y-6.f,12,12);
    g.setGradientFill(juce::ColourGradient(Colour(0xff64676b),x+2.f,y-4.f,black,x-2.f,y+3.f,false));
    g.fillEllipse(x-4.5f,y-4.5f,9,9);g.setColour(black);g.drawLine(x-2.f,y+2.f,x+2.f,y-2.f,1.65f);
}
void recessed(Graphics& g,Rect r){
    gradient(g,r,Colour(0xff090a0b),Colour(0xff535456),4);
    g.setColour(Colour(0xff080a0c));g.fillRoundedRectangle(r.reduced(2).toFloat(),3);
}
String db(float level){
    return level<.0001f?"-inf":String(juce::Decibels::gainToDecibels(level),1);
}
void meters(Graphics& g,Rect r,Meter m) {
    auto scaled=[](float v){return juce::jlimit(0.f,1.f,(juce::Decibels::gainToDecibels(v)+54)/54);};
    g.setColour(black);g.fillRect(r);r.reduce(2,2);
    int steps=std::max(1,r.getHeight()/4);
    for(float v:{m.l,m.r}){
        for(int i=0;i<steps;i++){
            float frac=(i+.5f)/steps;
            auto c=frac>.985f?red:frac>.82f?amber:cyan;
            g.setColour(scaled(v)>=frac?c:c.withAlpha(.1f));
            g.fillRect(r.getX(),r.getBottom()-4*i-3,5,3);
        }
        r.translate(7,0);
    }
    g.setColour(white);if(m.rms>.0001f)g.fillRect(r.getX()-14,r.getBottom()-std::max(1,(int)(scaled(m.rms)*r.getHeight())),12,1);
}
String valueText(const Param& p,float value){
    if(p.unit=="dB" && p.low==0 && p.high==2) return db(value)+" dB";
    if(p.unit=="pan")return std::abs(value)<.005f?"C":String(value<0?"L ":"R ")+String(juce::roundToInt(std::abs(value)*100));
    if(p.unit=="ratio%")return String(juce::roundToInt(value*100))+"%";
    return String(value,p.high-p.low<.1f?4:p.high-p.low<=2?2:p.high-p.low<100 || p.unit=="BPM"?1:0)+(p.unit.isEmpty()?"":" ")+p.unit;
}
Track* byId(Host& h,int id){for(auto& t:h.project().tracks)if(t.id==id)return &t;return nullptr;}
bool canRoute(const Project& p,int source,int target){
    std::vector<int> todo{target},seen;
    while(!todo.empty()){
        int id=todo.back();todo.pop_back();
        if(id==0)continue;
        if(source==id)return false;
        if(std::find(seen.begin(),seen.end(),id)!=seen.end())continue;
        seen.push_back(id);
        auto it=std::find_if(p.tracks.begin(),p.tracks.end(),[id](const Track& t){return t.id==id;});
        if(it==p.tracks.end())return false;
        todo.push_back(it->output);todo.push_back(it->sendTo);
    }
    return true;
}
void menu(Component& c,PopupMenu& m,std::function<void(int)> fn){
    Component::SafePointer<Component> safe(&c);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(&c).withStandardItemHeight(25),
                    [safe,fn=std::move(fn)](int i){if(i>0 && safe!=nullptr)fn(i);});
}
void change(Host& h,Fn fn){h.beginEdit();fn();h.changed();}
Key::Key(const String& s):juce::Button(s){setWantsKeyboardFocus(false);setMouseCursor(juce::MouseCursor::PointingHandCursor);}
void Key::bind(Component& parent,String label,Fn fn,String tooltip,Colour light,Icon symbol){
    setButtonText(label);setName(tooltip.isNotEmpty()?tooltip:label);setTooltip(tooltip);
    onClick=std::move(fn);accent=light;icon=symbol;parent.addAndMakeVisible(*this);
}
void Key::latch(bool state){if(active!=state){active=state;repaint();}}
void Key::paintButton(Graphics& g,bool hover,bool down){
    auto r=getLocalBounds().reduced(2);auto hot=active||down;auto c=hot?accent:hover?white:Colour(0xffccccca);
    if(!isEnabled())c=dim.darker(.7f);
    g.setColour(juce::Colours::black.withAlpha(.36f));g.fillRoundedRectangle(r.translated(-2,2).toFloat(),5);
    gradient(g,r.expanded(1),Colour(0xff090a0b),Colour(0xff414244),5);
    g.setColour(Colour(0xff08090a));g.fillRoundedRectangle(r.toFloat(),4);
    r.reduce(2,2);if(down)r.removeFromTop(2);else r.removeFromBottom(1);
    auto cap=hover?Colour(0xff424447):Colour(0xff353639);
    gradient(g,r,hot?cap.interpolatedWith(accent,.28f):Colour(0xff56575a),black,4);
    gradient(g,r.reduced(1),hot?cap.interpolatedWith(accent,.11f):cap,hot?Colour(0xff212225).interpolatedWith(accent,.08f):Colour(0xff222326),3);
    if(!down){
        g.setColour(white.withAlpha(.09f));
        g.drawHorizontalLine(r.getY()+1,(float)r.getX()+4,(float)r.getRight()-4);
        g.setColour(black.withAlpha(.25f));
        g.drawHorizontalLine(r.getBottom()-2,(float)r.getX()+4,(float)r.getRight()-4);
    }
    if(hot && isEnabled()) {
        g.setColour(accent.withAlpha(.72f));g.fillRect(r.getCentreX()-std::min(10,r.getWidth()/4),r.getY(),std::min(20,r.getWidth()/2),1);
    }
    if(icon==None){ui::text(g,r.reduced(2,0),getButtonText(),r.getHeight()<18?11.5f:13.f,c,Justification::centred,true);return;}
    float x=(float)r.getCentreX(),y=(float)r.getCentreY();juce::Path path;g.setColour(c);
    switch(icon){
        case Start:path.addTriangle(x-4,y-6,x+6,y,x-4,y+6);g.fillPath(path);break;
        case Pause:for(float i:{-4.f,1.f})g.fillRect(x+i,y-5,3.f,10.f);break;
        case Stop:g.fillRect(x-5,y-5,10.f,10.f);break;
        case Rec:g.setColour(red);g.fillEllipse(x-5,y-5,10,10);if(hot)g.drawEllipse(x-7,y-7,14,14,1);break;
        case Power:path.addCentredArc(x,y,5,5,0,.6f,5.68f,true);g.drawLine(x,y-7,x,y,1.7f);break;
        case Undo:case Redo:{float s=icon==Undo?1.f:-1.f;path.startNewSubPath(x+5*s,y+4);path.quadraticTo(x+5*s,y-3,x-4*s,y-2);path.lineTo(x,y-6);path.startNewSubPath(x-4*s,y-2);path.lineTo(x,y+2);break;}
        case Left:case Right:{auto s=icon==Left?1.f:-1.f;path.startNewSubPath(x+2*s,y-4);path.lineTo(x-2*s,y);path.lineTo(x+2*s,y+4);break;}
        case Add:g.drawLine(x-5,y,x+5,y,1.6f);g.drawLine(x,y-5,x,y+5,1.6f);break;
        default:break;
    }
    g.strokePath(path,juce::PathStrokeType(1.7f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
}
void Dial::bind(Component& parent,Host& h,Param p,Value get,Setter set,Colour c){
    host=&h;param=std::move(p);read=std::move(get);write=std::move(set);accent=c;
    setName(param.name);setTooltip(param.guide);setMouseCursor(juce::MouseCursor::UpDownResizeCursor);parent.addAndMakeVisible(*this);
}
float Dial::norm() const {
    auto v=juce::jlimit(param.low,param.high,read());
    if(param.low>0 && param.high/param.low>30)return std::log(v/param.low)/std::log(param.high/param.low);
    return (v-param.low)/(param.high-param.low);
}
void Dial::describe(){if(host && isEnabled())host->guide(param.name,valueText(param,read()),param.guide);}
void Dial::apply(float v,bool begin){
    if(!isEnabled()||!write)return;
    v=juce::jlimit(0.f,1.f,v);
    if(begin)host->beginEdit();
    write(param.low>0 && param.high/param.low>30 ? param.low*std::pow(param.high/param.low,v) : param.low+(param.high-param.low)*v);
    host->changed();describe();repaint();
}
void Dial::mouseDown(const MouseEvent&){dragStart=norm();editing=false;describe();repaint();}
void Dial::mouseDrag(const MouseEvent& e){
    auto distance=e.getDistanceFromDragStartY();
    if(distance!=0||editing){
        auto scale=fader?(float)std::max(40,getHeight()-40):145.f;
        apply(dragStart-distance/(scale*(e.mods.isShiftDown()?8.f:1.f)),!editing);editing=true;
    }
}
void Dial::mouseUp(const MouseEvent&){editing=false;repaint();}
void Dial::mouseDoubleClick(const MouseEvent&){
    if(!isEnabled())return;
    host->beginEdit();write(param.initial);host->changed();describe();repaint();
}
void Dial::mouseWheelMove(const MouseEvent& e,const juce::MouseWheelDetails& w){if(w.deltaY!=0)apply(norm()+std::copysign(e.mods.isShiftDown()?.002f:.02f,w.deltaY),true);}
void Dial::mouseEnter(const MouseEvent&){describe();repaint();}
void Dial::mouseExit(const MouseEvent&){repaint();}
void Dial::paint(Graphics& g){
    auto r=getLocalBounds();auto amount=norm();
    auto ink=isEnabled()?(isMouseOverOrDragging()?white:accent):dim.darker(.65f);
    if(fader){
        auto rail=r.withTrimmedBottom(17).reduced(1,11);
        int x=rail.getCentreX(),y=rail.getBottom()-juce::roundToInt(rail.getHeight()*amount);
        g.setColour(black);g.fillRoundedRectangle(x-3.f,rail.getY()-4.f,6,rail.getHeight()+8.f,2);
        for(int i=0;i<=10;++i){
            int a=rail.getBottom()-i*rail.getHeight()/10;
            g.setColour(i==5?amber:dim.withAlpha(.5f));g.fillRect(x-14,a,i%5==0?8:4,1);
        }
        Rect cap(x-12,y-9,24,18);
        g.setColour(black);g.fillRoundedRectangle(cap.expanded(1).translated(-1,2).toFloat(),3);
        gradient(g,cap,Colour(0xff828487),Colour(0xff1c1d20),2);
        gradient(g,cap.reduced(1),Colour(0xff424347),Colour(0xff252628),2);
        g.setColour(ink);g.fillRect(x-10,y-1,20,2);
        text(g,r.removeFromBottom(17),db(read()),12,white,Justification::centred,true,true);return;
    }
    if(!tiny){
        text(g,r.removeFromBottom(16),valueText(param,read()),12.5f,ink,Justification::centred,false,true);
        text(g,r.removeFromTop(16),param.name.toUpperCase(),12,white,Justification::centred,true);
    }
    float x=(float)r.getCentreX(),y=(float)r.getCentreY();
    float rad=std::max(6.f,.5f*std::min(r.getHeight(),r.getWidth())-(tiny?3:8));
    constexpr float maxAngle=2.36f;
    float theta=(amount*2-1)*maxAngle;
    if(!tiny){
        for(int n=0;n<=20;n++){
            float a=maxAngle*(n*.1f-1),l=rad+4,u=rad+(n%5==0?7:5.5f);
            g.setColour(n<=amount*20?ink:dim.darker(.7f));g.drawLine(x+l*std::sin(a),y-l*std::cos(a),x+u*std::sin(a),y-u*std::cos(a),1.3f);
        }
    }
    // Machined edge, fine knurling and a directional witness line.
    auto disk=[&](float radius,Colour a,Colour b){
        g.setGradientFill(juce::ColourGradient(a,x+radius*.6f,y-radius,b,x-radius*.6f,y+radius,false));
        g.fillEllipse(x-radius,y-radius,2*radius,2*radius);
    };
    for(int i=0;i<5;i++){
        float bump=rad*(.025f+.018f*i);
        g.setColour(juce::Colours::black.withAlpha(.16f));
        g.fillEllipse(x-rad-2.8f*bump,y-rad+1.4f*bump,2*(rad+bump),2*(rad+bump));
    }
    disk(rad+1,Colour(0xff08090b),black);
    disk(rad,Colour(0xff95979a),Colour(0xff16181a));
    if(rad>18)for(int k=0;k<28;k++){
        auto a=k*juce::MathConstants<float>::twoPi/28+theta;
        g.setColour(black.withAlpha(.65f));g.drawLine(x+rad*std::sin(a),y-rad*std::cos(a),x+(rad-3)*std::sin(a),y-(rad-3)*std::cos(a),1.5f);
    }
    disk(rad*.87f,Colour(0xff55565a),Colour(0xff111216));
    disk(rad*.84f,Colour(0xff43454a),Colour(0xff25272b));
    g.setColour(ink);g.drawLine(x+.46f*rad*std::sin(theta),y-.46f*rad*std::cos(theta),x+.79f*rad*std::sin(theta),y-.79f*rad*std::cos(theta),2);
    if(automation)led(g,(int)x,(int)y,cyan,true,4);
}
}
