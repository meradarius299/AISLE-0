#pragma once
#include "Shift.hpp"
#include "Immersion.hpp"
#include <glm/gtc/quaternion.hpp>
#include "Menu.hpp"
#include "SceneView.hpp"
#include "CinematicTour.hpp"
#include "Model3D.hpp"
#include "ShadowMaps.hpp"
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <fstream>
#include <stdexcept>
#include <vector>
#include <unordered_map>

namespace gps {
// Release GPU resources before leaving the game loop.
class ShiftRenderer {
    using Color=glm::vec4;
    using V=glm::vec3;
    using M=glm::mat4;
    enum Index { Card, Torch, Cells, Case, Annex, Door, Screens, OpenTill, ClosedTill, Locked, Granted, Desk, SignA, SignB, SignC, Fuse, Slip1, Slip2, Slip3, Badge, Led, Medicine, Record, Clock, OldKey, Count };
    Model3D obj[Count];
    Shader world{}, hud{};
    GLuint atlas=0,vao=0,vbo=0,rawDepth=0;
    GLint cabin=-1, ride=-1, bottles=-1;
    GLint model=-1,viewLoc=-1,proj=-1,mode=-1,accent=-1,fog=-1,density=-1,light=-1,size=-1;
    struct Glyph { float x,y,w,h,left,top,advance; };
    struct Vertex2 { float x,y,u,v; Color tint; };
    std::unordered_map<int,Glyph> glyphs;
    std::vector<Vertex2> vertices;
    float w=1280,h=720,scale=1;
    const Color ink{.004f,.010f,.015f,.94f}, paper{.94f,.925f,.84f,1},
          muted{.53f,.655f,.68f,1}, amber{1,.51f,.093f,1}, mint{.19f,.81f,.66f,1},
          edge{.058f,.095f,.109f,1}, black{.001f,.002f,.004f,.86f};

    void matrices(const M& view,const M& projection) {
        world.useShaderProgram();
        glUniformMatrix4fv(viewLoc,1,GL_FALSE,glm::value_ptr(view));
        glUniformMatrix4fv(proj,1,GL_FALSE,glm::value_ptr(projection));
    }
    void put(int id,V p=V(0.f),int pass=0,float emphasis=0) {
        putModel(id,glm::translate(M(1.f),p),pass,emphasis);
    }
    void putModel(int id,const M& m,int pass,float emphasis) {
        glUniformMatrix4fv(model,1,GL_FALSE,glm::value_ptr(m));
        glUniform1i(mode,pass);
        glUniform1f(accent,emphasis);
        obj[id].Draw(world);
    }
    // Text and rectangles share one atlas. Screen coordinates start at the top.
    void rect(float x,float y,float a,float b,Color c,float u=4,float v=4,float du=0,float dv=0) {
        u/=2048; v/=1024; du/=2048; dv/=1024;
        Vertex2 l{x,y,u,v,c},r{x+a,y,u+du,v,c},s{x+a,y+b,u+du,v+dv,c},t{x,y+b,u,v+dv,c};
        vertices.insert(vertices.end(),{l,r,s,l,s,t});
    }
    // Space Grotesk. Use 0 for body text, 1 for keys and 2 for secondary text.
    float text(float x,float y,float px,const std::string& str,Color c,int font=0,bool measure=false) {
        float k=px/48.f, pen=x;
        for(std::size_t i=0;i<str.size();) {
            unsigned ch=static_cast<unsigned char>(str[i++]);
            int extra=ch<128?0:ch<224?1:ch<240?2:3;
            if(extra) ch &= 0x7fu>>(extra+1);
            while(extra-->0 && i<str.size()) ch=(ch<<6)|(str[i++]&63);
            auto it=glyphs.find(font*65536+int(ch));
            if(it==glyphs.end()) continue;
            const auto& g=it->second;
            if(!measure) rect(pen+g.left*k,y+g.top*k,g.w*k,g.h*k,c,g.x,g.y,g.w,g.h);
            pen+=g.advance*k;
        }
        return pen-x;
    }
    float width(float px,const std::string& str,int font=0){return text(0,0,px,str,paper,font,true);}
    void key(float x,float y,const char* s,Color c,float a=24) {
        rect(x,y,a,23,c);
        text(x+(a-width(14,s,1))*.5f,y+16,14,s,ink,1);
    }
    void diamond(float x,float y, Color c) {
        for(int i=-7;i<=7;++i) {
            float d=7.f-std::abs(i);
            rect(x+i-1.6f,y-d-1.6f,3.8f,3.8f,black);rect(x+i-1.6f,y+d-1.6f,3.8f,3.8f,black);
        }
        for(int i=-7;i<=7;++i) {
            float d=7.f-std::abs(i);
            rect(x+i-.6f,y-d-.6f,1.8f,1.8f,c);rect(x+i-.6f,y+d-.6f,1.8f,1.8f,c);
        }
    }
    static constexpr float panelW=638,panelH=626,floorTop=98,rowPitch=39;
public:
    static int floorAt(float x,float y) {
        x-=(1280-panelW)*.5f;
        y-=(720-panelH)*.5f+floorTop;
        if(x<28 || x>panelW-28 || y<0 || y>=rowPitch*(Descent::Last+1) ||
           std::fmod(y,rowPitch)>35) return -1;
        return int(y/rowPitch);
    }
private:
    void liftPanel(const Shift& s) {
        const auto& lift=s.lift;
        const float x=(w-panelW)*.5f,y=(h-panelH)*.5f;
        const Color off{.029f,.042f,.05f,1},dim{.28f,.33f,.34f,1};
        rect(0,0,w,h,{0,0,0,.68f});
        rect(x,y,panelW,panelH,{.004f,.009f,.014f,.98f});
        rect(x,y,panelW,4,amber);
        text(x+30,y+37,16,"FREIGHT LIFT   /   013",amber,1);
        text(x+28,y+83,36,"Choose floor",paper);
        const std::string power=lift.power?"POWER ON":"FUSES   "+std::to_string(s.quest.installed)+" / 3";
        const auto lamp=lift.power?mint:amber;
        const float px=x+panelW-30-width(16,power,1);
        rect(px-19,y+26,9,9,lamp);
        text(px,y+37,16,power,lamp,1);
        for(int i=0;i<=Descent::Last;i++) {
            const float top=y+floorTop+rowPitch*i;
            const bool focus=lift.selection==i,here=lift.currentFloor()==i,ready=s.canTravel(i);
            const Color fg=focus?ink:here?mint:ready?paper:dim;
            const char* name=Descent::names[i];
            const char* status=here?"HERE":ready?"AVAILABLE":"LOCKED";
            rect(x+28,top,panelW-56,35,focus?amber:off);
            rect(x+28,top,4,35,focus?paper:here?mint:ready?amber:edge);
            text(x+48,top+25,21,Descent::labels[i],fg,1);
            text(x+120,top+24,19,name,fg);
            const float left=x+panelW-48-width(15,status,1);
            text(left,top+23,15,status,!focus && ready?amber:fg,1);
            if(!here && !ready) {
                rect(left-20,top+11,9,9,fg);
                rect(left-18,top+13,5,6,focus?amber:off);
                rect(left-22,top+17,13,9,fg);
            }
        }
        text(x+30,y+548,18,s.liftHint(),paper);
        rect(x+28,y+560,panelW-56,1,edge);
        key(x+30,y+579,"0 - 9",paper,56);
        text(x+96,y+596,16,"Floor",paper);
        key(x+189,y+579,"UP / DOWN",paper,93);
        text(x+292,y+596,16,"Select",paper);
        key(x+373,y+579,"E / LMB",paper,76);
        text(x+459,y+596,16,"Go",paper);
        key(x+507,y+579,"ESC",paper,42);
        text(x+558,y+596,16,"Back",paper);
    }
    // 07 | Derive the journal and inventory from the same game state.
    void journal(const Shift& s) {
        const auto& q=s.quest;
        float x=(w-1030)/2, y=(h-584)/2;
        rect(0,0,w,h,{.001f,.002f,.003f,.76f});
        rect(x,y,1030,584,ink);rect(x,y,1030,4,amber);
        text(x+40,y+48,15,"AISLE 0     /     NIGHT SHIFT",amber,1);
        text(x+40,y+103,44,"Shift log",paper);
        key(x+905,y+37,"J",paper);text(x+939,y+55,16,"Close",paper);
        rect(x+40,y+127,950,1,edge);
        const char* labels[]={"Close register 02","Collect keycard 013","Enter stockroom 013",
            "Recover three fuses","Restore B6 power","Return to lift 013 for B5","Clock out at register 02"};
        bool done[]={s.closed,s.hasCard,s.complete,q.collected()==3,s.lift.power,s.lift.visitedBrick,q.ending!=Quest07::None};
        int total=0;
        for(int i=0;i<7;i++) {
            float yy=y+217+i*37.f;
            if(done[i]) ++total;
            rect(x+42,yy-14,15,15,done[i]?mint:muted);
            if(!done[i]) rect(x+44,yy-12,11,11,ink);
            text(x+76,yy,21,labels[i],done[i]?mint:paper);
            if(i==3 || i==4) text(x+474,yy,17,std::to_string(i==3?q.collected():q.installed)+" / 3",muted,1);
        }
        text(x+40,y+173,16,"MAIN OBJECTIVES",muted,1);
        text(x+474,y+173,17,std::to_string(total)+" / 7",amber,1);
        rect(x+40,y+474,510,1,edge);
        text(x+40,y+511,19,s.objective(),amber);
        text(x+40,y+544,16,s.hint(),paper);
        if(s.call==Shift::Call::Ringing)
            text(x+40,y+570,15,"Optional call   /   Left wall by the B6 lift",mint);
        rect(x+594,y+152,1,392,edge);
        text(x+640,y+173,16,"OPTIONAL    /    THE OTHER SHIFT",muted,1);
        const Color sheet{.94f,.884f,.733f,1}, type{.014f,.024f,.026f,1};
        const char* slip[]={"AISLE 0     /     RECEIPT 013","EMPLOYEE 713     MARA VALE","CLOCK OUT        NO RECORD"};
        for(int i=0;i<3;i++) {
            float yy=y+200+i*64.f;
            rect(x+640,yy,346,61,q.slips[i]?sheet:edge);
            if(q.slips[i]) {
                text(x+655,yy+37,17,slip[i],type,1);
                for(int j=0;j<35;j++) rect(x+643+j*9.8f,yy+58,4,3,ink);
            } else text(x+657,yy+37,16,"FRAGMENT   0"+std::to_string(i+1),muted,1);
        }
        text(x+640,y+427,18,"Receipt 013",paper);
        text(x+918,y+427,16,std::to_string(q.pieces())+" / 3",q.pieces()==3?mint:amber,1);
        text(x+640,y+461,18,q.badge?"Staff badge 713   /   Mara Vale":"Find the lost staff badge",q.badge?mint:paper);
        const char* clue=!q.slips[0]?"Check the crate by the store entrance.":
            !q.slips[1]?"Check the single crate inside 013.":!q.slips[2]?"Check maintenance desk A.":
            !q.badge?"Check maintenance desk B.":"Two employees. One last punch.";
        text(x+640,y+504,16,clue,amber);
        text(x+640,y+543,14,"ESC    /    SETTINGS    /    SAVE OR LOAD",muted,1);
    }
    void ending(const Shift& s) {
        bool both=s.quest.ending==Quest07::Together;
        Color accent=both?mint:amber;
        float x=(w-900)/2, y=(h-400)/2;
        rect(0,0,w,h,{.002f,.002f,.002f,.79f});
        rect(x,y,900,400,ink);rect(x,y,6,400,accent);
        text(x+50,y+58,17,both?"SECRET ENDING     /     02":"ENDING     /     01",accent,1);
        text(x+48,y+146,57,both?"Two names on the slip":"One name on the slip",paper);
        text(x+50,y+208,22,both?"Register 02 prints a second line. Mara Vale, 03:13.":"The register prints your name. The doors slide open.",paper);
        text(x+50,y+246,22,both?"You hold the door. This time, someone walks out with you.":"Behind you, the lift starts down again.",muted);
        rect(x+50,y+294,800,1,edge);
        key(x+50,y+332,"ENTER",accent,72);
        text(x+138,y+350,17,"Keep exploring",paper);
        text(x+667,y+350,16,"AISLE 0   /   013",accent,1);
    }
    void play(const Shift& s,const M& view,const M& projection,bool visible,float stamina) {
        const M vp=projection*view;
        const Color red{1.f,.055f,.042f,1};
        if(s.hunter.caught) {
            rect(0,0,w,h,{.008f,.0002f,.0002f,glm::min(1.f,.58f+s.deathTime*.62f)});
            text((w-width(56,"CAUGHT"))*.5f,h*.5f,56,"CAUGHT",red);
            text((w-width(18,"Restoring checkpoint"))*.5f,h*.5f+44,18,"Restoring checkpoint",paper);
            return;
        }
        // Keep both meters visible at full stamina and zero fear.
        rect(30,h-144,242,70,ink);
        auto meter=[&](float y,const char* label,float amount,Color fill) {
            text(43,y+5,14,label,fill,1);
            rect(125,y-4,94,8,edge);
            rect(125,y-4,.94f*amount,8,fill);
            std::string number=std::to_string(int(std::round(amount)));
            text(258-width(14,number,1),y+5,14,number,paper,1);
        };
        meter(h-123,"FEAR",s.fear,red);
        meter(h-94,"STAMINA",stamina,Color(.33f,.78f,.98f,1));
        if(s.doses) {
            rect(30,h-187,194,39,ink);
            key(41,h-179,"H",mint);
            text(78,h-162,16,"Medicine   x"+std::to_string(s.doses),paper);
        }
        const float cx=w*.5f,cy=h*.5f;
        const Color col=s.complete?mint:amber;
        std::string title=visible?s.objective():u8"Store hidden";
        const int shown=s.lift.phase==Descent::Travel?s.lift.destination:s.lift.currentFloor();
        if(visible && shown==Descent::Mansion && !s.lift.busy() && !s.lift.inCabin) {
            const auto eye=V(glm::inverse(view)[3]);
            if(eye.x<12.2f && eye.z>-13.f && s.lift.support.surface>4.4f)
                title=s.lift.support.surface>8.5f?"Library gallery":"Library";
            else if(eye.x>55.f && eye.z<-33.f && eye.z>-38.f)
                title="East reading room";
        }
        if(visible && !s.lift.busy() && !s.lift.inCabin) {
            const float floorY=s.lift.support.surface;
            if(shown==Descent::Factory)
                title=floorY>3.2f?"Factory galleries":"Factory floor";
            if(shown==Descent::Metro) {
                const auto eye=V(glm::inverse(view)[3]);
                title=floorY<-.4f?"Track access":eye.z<-90.f?"Station concourse":
                      eye.x<19.03f?"Metro car":"Metro platform";
            }
            if(shown==Descent::Sewer)
                title=floorY>32.f?"Upper tunnels":floorY>1.f?"Shaft stairs":
                      floorY<-4.f?"Drainage channels":"Sewer access";
            if(shown==Descent::Hospital)
                title=floorY>9.f?"Upper wards":floorY>5.f?"Main corridor":"Hospital entrance";
            if(shown==Descent::Pool)
                title=floorY<-70.f?"Shaft floor":floorY<-15.f?"Lower tunnels":
                      floorY<-4.f?"Service tunnels":floorY>2.f?"Pool gallery":"Blood pool";
        }
        if(visible && Descent::extra(shown))
            title=std::string(Descent::labels[shown])+"   /   "+title;
        const float bar=width(19,title)+64;
        rect(30,28,bar,46,ink);
        diamond(52,51,col);
        text(74,58,19,title,paper);
        if(visible && shown==Descent::Pool && !s.lift.busy() && !s.lift.inCabin) {
            if(s.feet.water>.025f) {
                const Color blue(.48f,.86f,1.f,1.f);
                const auto depth=std::to_string(int(std::round(s.feet.water*100.f)));
                const auto speed=std::to_string(int(std::round(s.lift.speedFactor()*100.f)));
                const auto line="WADING   "+depth+" cm    /    SPEED "+speed+"%";
                const float length=width(15,line)+28;
                rect(30,79,length,39,ink);
                rect(30,115,length*glm::min(1.f,s.feet.water/.72f),3,blue);
                text(44,103,15,line,blue,1);
            }
            const auto eye=V(glm::inverse(view)[3]);
            for(const auto& route:Descent::routes) if(route.floor==shown) {
                for(const auto& pad:{route.upper,route.lower}) {
                    if(std::abs(s.lift.support.surface-pad.y)>.48f) continue;
                    const V point(pad.x,pad.y+1.18f-s.lift.depth,pad.z);
                    const float distance=glm::length(glm::vec2(eye.x-point.x,eye.z-point.z));
                    if(distance>9.f || distance<.72f) continue;
                    auto clip=vp*glm::vec4(point,1.f);
                    if(clip.w<=0 || std::abs(clip.x)>=clip.w || std::abs(clip.y)>=clip.w) continue;
                    const auto label="Service lift   "+std::to_string(int(std::ceil(distance)))+" m";
                    const float span=width(14,label)+24;
                    const float x=glm::clamp(cx*(1+clip.x/clip.w),span*.5f,w-span*.5f);
                    const float y=cy*(1-clip.y/clip.w);
                    rect(x-span*.5f,y-37,span,27,ink);
                    text(x-span*.5f+12,y-18,14,label,mint);
                    diamond(x,y,mint);
                }
            }
        }
        if(!visible) text(49,98,15,"SHIFT + F5   /   level 2 or 3",paper,1);
        rect(w-192,h-70,162,42,ink);
        key(w-182,h-60,"TAB",paper,41);
        text(w-128,h-43,15,"Inventory",paper);
        if(s.hasTorch) {
            rect(30,h-70,202,42,ink);
            key(41,h-60,"F",s.lit?amber:paper);
            Color power=s.lowBattery()?Color(1,.17f,.075f,1):s.lit?amber:mint;
            rect(77,h-52,83,7,edge);
            rect(77,h-52,.83f*s.charge,7,power);
            text(174,h-43,15,std::to_string(int(std::ceil(s.charge)))+"%",power,1);
        }
        rect(w-192,28,162,42,ink);
        key(w-182,38,"J",paper);
        text(w-143,55,16,"Shift log",paper);
        if(s.lift.below && !s.lift.power) {
            using State=Pursuit::State;
            const auto& hunter=s.hunter;
            if(hunter.active && hunter.state!=State::Patrol && !hunter.caught) {
                const bool chase=hunter.chasing();
                const char* status=chase?"CHASE":hunter.state==State::Search?"SEARCHING":"INVESTIGATING";
                const Color color=chase?red:amber;
                rect(295,79,150,32,ink);
                rect(295,79,3,32,color);
                text(308,101,15,status,color,1);
            }
            rect(30,79,260,32,ink);
            text(43,101,15,"Fuses  "+std::to_string(s.quest.collected())+"/3    Fitted  "+std::to_string(s.quest.installed)+"/3",amber,1);
        }
        if(visible) for(int i=0;i<Shift::EndTargets;++i) {
            auto id=static_cast<Shift::Target>(i);
            if(!s.marker[i] || s.focus==id) continue;
            auto b=s.interactionBounds(id);
            auto clip=vp*glm::vec4(b.center+V(0,b.half.y+.08f-s.lift.depth+.009f*std::sin(s.time*3.f),0),1);
            if(clip.w>.02f && std::abs(clip.x)<clip.w && std::abs(clip.y)<clip.w)
                diamond(cx*(1+clip.x/clip.w),cy*(1-clip.y/clip.w),amber);
        }
        rect(cx-3,cy-3,6,6,black);rect(cx-1.65f,cy-1.65f,3.3f,3.3f,paper);
        if(visible && s.focus!=Shift::Nothing) {
            for(int i:{-1,1}) {
                rect(cx+i*11-3,cy-1,6,2,amber);rect(cx-1,cy+i*11-3,2,6,amber);
            }
            const float a=width(18,s.prompt())+116;
            rect(cx-a/2,h-142,a,49,ink);key(cx-a/2+13,h-129,"E / LMB",amber,76);
            text(cx-a/2+101,h-111,18,s.prompt(),paper);
        }
        if(s.call==Shift::Call::Answered || s.toastTime>0) {
            const std::string line=s.call==Shift::Call::Answered?s.phoneSubtitle():s.toast;
            float a=width(16,line,2);
            rect(cx-a/2-16,h-86,a+32,36,ink);
            text(cx-a/2,h-62,16,line,mint,2);
        }
    }
    // 05B | Three rows of five slots. Empty slots hold -1.
    static constexpr int cols=5, rows=3, capacity=cols*rows;
    static constexpr float cellW=192,cellH=164,gap=10;
    static constexpr float gridW=cols*(cellW+gap)-gap, gridH=rows*(cellH+gap)-gap;
    using Bag=Shift::Bag;
    static int mesh(int id) {
        if(id==Shift::BrickCells) return Cells;
        if(id==Shift::Vinyl) return Record;
        if(id==Shift::BrickKey) return OldKey;
        return id<=Shift::Cells?id:id<=Shift::FuseC?Fuse:
               id>=Shift::MedicineA?Medicine:Slip1+(id-Shift::Slip1);
    }
    static int slotMesh(const Bag& bag,int index) {
        return index<bag.count?mesh(bag.items[index]):-1;
    }
public:
    // The pointer is in the same centered 1280 x 720 space as the menu.
    static int slotAt(float x,float y) {
        x-=(1280.f-gridW)*.5f;
        y-=(720.f-gridH)*.5f+36.f;
        if(x<0 || y<0 || x>=gridW || y>=gridH ||
           std::fmod(x,cellW+gap)>=cellW || std::fmod(y,cellH+gap)>=cellH) return -1;
        return int(y/(cellH+gap))*cols+int(x/(cellW+gap));
    }
private:
    // Align the border, caption and 3D preview with one slot origin.
    glm::vec2 cell(int row,int col) const {
        return {(w-gridW)*.5f + col*(cellW+gap),
                (h-gridH)*.5f + 36.f + row*(cellH+gap)};
    }
    void inventory(const Shift& s, const Bag& bag) {
        const auto first=cell(0,0);
        const float x=first.x,y=first.y-72.f;
        const Color background{.0025f,.005f,.008f,.95f};
        const Color empty{.010f,.016f,.020f,.97f};
        const Color rim{.032f,.048f,.059f,1};
        rect(0,0,w,h,{.001f,.002f,.003f,.82f});
        rect(x-26,y-15,gridW+52,gridH+113,background);
        // Keep the inventory header on a single line.
        for(int i=0;i<4;i++) rect(x+(i%2)*14,y+16+(i/2)*14,11,11,i==3?paper:amber);
        text(x+41,y+42,35,"Inventory",paper);
        if(!s.bagNotice.empty()) text(x+240,y+35,17,s.bagNotice,amber);
        else if(bag.count) {
            key(x+245,y+17,"G",amber);
            text(x+282,y+35,17,"Drop selected   /   Right click to drop",paper);
        }
        const std::string amount=std::to_string(bag.count)+" / "+std::to_string(capacity);
        text(x+gridW-140-width(18,amount),y+35,18,amount,muted);
        rect(x+gridW-120,y+16,1,25,edge);
        key(x+gridW-98,y+17,"TAB",paper,42);
        text(x+gridW-45,y+35,17,"Close",paper);
        for(int r=0;r<rows;r++) for(int c=0;c<cols;c++) {
            const auto p=cell(r,c);
            const int item=slotMesh(bag,r*cols+c);
            const bool focus=item>=0 && r*cols+c==s.selection;
            rect(p.x,p.y,cellW,cellH,focus?amber:item<0?rim:edge);
            const float pad=focus?3.f:1.f;
            rect(p.x+pad,p.y+pad,cellW-2*pad,cellH-2*pad,
                 focus?Color(.074f,.05f,.025f,1):item<0?empty:Color(.019f,.035f,.043f,1));
            if(item<0) continue;  // Empty slots reveal no items or hints.
            rect(p.x+1,p.y+1,cellW-2,2,amber);
            rect(p.x+pad,p.y+cellH-40,cellW-2*pad,40-pad,focus?Color(.14f,.073f,.024f,1):Color(.010f,.020f,.026f,1));
            const char* label=item==Record?"Vinyl record":item==Medicine?"Medicine":item==Card?"Keycard 013":item==Torch?"Flashlight":
                item==OldKey?"Old key":item==Cells?"AA batteries":item==Fuse?"Ceramic fuse":
                item==Badge?"Staff badge 713":item==Slip1?"Receipt 013   /   1":
                item==Slip2?"Receipt 013   /   2":"Receipt 013   /   3";
            text(p.x+13,p.y+cellH-14,17,label,paper);
            if(item==Medicine) key(p.x+cellW-35,p.y+cellH-32,"H",mint);
            if(item==Torch || item==Cells) key(p.x+cellW-35,p.y+cellH-32,item==Torch?"F":"R",muted);
            if(item==Torch) {
                rect(p.x+14,p.y+113,cellW-28,3,edge);
                rect(p.x+14,p.y+113,(cellW-28)*s.charge*.01f,3,s.lowBattery()?amber:mint);
            }
        }
    }
    static V previewEye(int id) {
        return id==Medicine?V(.37f,.32f,1):id>=Fuse?V(.06f,1,.36f):id==Card?V(.22f,1,.47f):
               id==Torch?V(.55f,.52f,1):V(.6f,.37f,1);
    }

    // Keep a picked mesh in eye space as the player turns. Ease up from its
    // actual projected position, turn its face into view, then tuck it away.
    void collect(const Immersion& effects,const M& projection) {
        bool first=true;
        for(int i=0;i<Shift::EndTargets;i++) {
            const auto& item=effects.pickups[i];
            if(item.progress>=1.f) continue;
            if(first) {
                glClear(GL_DEPTH_BUFFER_BIT);
                matrices(M(1.f),projection);
                glUniform1i(mode,2);
                first=false;
            }
            const int id=mesh(i);
            const float t=item.progress;
            const float raise=glm::smoothstep(0.f,.44f,t);
            const float store=glm::smoothstep(.48f,1.f,t);
            const V origin(item.from[3]);
            const float depth=glm::mix(-origin.z,.54f,raise);
            const glm::vec2 lens(projection[0][0],projection[1][1]);
            glm::vec2 ndc=glm::vec2(origin)*lens/glm::max(.10f,-origin.z);
            ndc=glm::mix(ndc,glm::vec2(.20f,.14f),raise);
            ndc=glm::mix(ndc,glm::vec2(1.f-222.f/w,98.f/h-1.f),store);
            ndc.y+=.13f*std::sin(3.141593f*store);
            auto face=glm::lookAt(previewEye(id),V(0),V(0,1,0));
            if(id==Medicine) face=glm::rotate(face,1.35f,V(0,1,0));
            const auto rot=glm::slerp(glm::quat_cast(item.from),glm::quat_cast(face),raise);
            const float radius=glm::max(.01f,glm::length(obj[id].bounds().half));
            const float size=glm::mix(1.f,.19f*depth/(lens.y*radius),raise)*(1.f-.99f*store);
            M m=glm::translate(M(1),V(ndc*depth/lens,-depth));
            m=glm::rotate(m,-.42f*store,V(0,0,1))*glm::mat4_cast(rot);
            m=glm::scale(m,V(size));
            if(id==Medicine) m=glm::translate(m,V(0,-.089f,0));
            glUniformMatrix4fv(model,1,GL_FALSE,glm::value_ptr(m));
            obj[id].Draw(world);
        }
    }
    // Restore depth testing for previews. Viewport coordinates start at the bottom.
    void inspect(const Bag& bag) {
        if(!bag.count) return;
        glClear(GL_DEPTH_BUFFER_BIT);
        for(int row=0;row<rows;row++) for(int col=0;col<cols;col++) {
            int id=slotMesh(bag,row*cols+col);
            if(id<0) continue;
            const auto p=cell(row,col);
            const float a=cellW-12,b=cellH-55;
            glViewport(int((p.x+6)*scale),int((h-p.y-6-b)*scale),int(a*scale),int(b*scale));
            const float r=id==OldKey?.065f:id==Record?.17f:id==Medicine?.115f:id>=Fuse?.128f:id==Card?.096f:id==Torch?.112f:.092f;
            V from=previewEye(id);
            matrices(glm::lookAt(from,V(0),V(0,1,0)),glm::ortho(-a*r/b,a*r/b,-r,r,.01f,5.f));
            put(id,id==Medicine?V(0,-.089f,0):V(0),2);
        }
    }
public:
    ~ShiftRenderer() {
        if(vao) glDeleteVertexArrays(1,&vao);
        if(vbo) glDeleteBuffers(1,&vbo);
        if(atlas) glDeleteTextures(1,&atlas);
        if(rawDepth) glDeleteSamplers(1,&rawDepth);
        if(hud.shaderProgram) glDeleteProgram(hud.shaderProgram);
        if(world.shaderProgram) glDeleteProgram(world.shaderProgram);
    }
    void load(const std::string& dir,const std::string& dir07) {
        const char* files[Count]={"card","torch","battery","case","annex","service","lit","active","closed","reader0","reader1"};
        const char* files07[]={"desk","signA","signB","signC","fuse","slip0","slip1","slip2","badge","led"};
        for(int i=0;i<Desk;++i) obj[i].LoadModel(dir+files[i]+".obj");
        obj[Medicine].LoadModel("models/below/pills.obj");
        obj[Record].LoadModel("models/brick/record.obj");
        obj[Clock].LoadModel("models/brick/clock.obj");
        obj[OldKey].LoadModel("models/brick/key.obj");
        for(int i=Desk;i<Medicine;++i) obj[i].LoadModel(dir07+files07[i-Desk]+".obj");
        world.loadShader("shaders/basic.vert","shaders/shift.frag");
        auto loc=[&](const char* name) {
            GLint id=glGetUniformLocation(world.shaderProgram,name);
            if(id<0) throw std::runtime_error(std::string("05: shift.frag / ")+name);
            return id;
        };
        cabin=loc("cabinOnly");ride=loc("ride");
        bottles=loc("bottles");
        model=loc("model");viewLoc=loc("view");proj=loc("projection");
        mode=loc("mode");accent=loc("emphasis");light=loc("torchOn");
        fog=loc("fogColor");density=loc("fogDensity");
    }
    void loadHud(const std::string& dir) {
        hud.loadShader("shaders/hud.vert","shaders/hud.frag");
        size=glGetUniformLocation(hud.shaderProgram,"size");
        if(size<0) throw std::runtime_error("05: check shaders/hud.vert + hud.frag");
        // Read the same depth arrays as the lighting pass, without PCF comparison.
        glProgramUniform1i(hud.shaderProgram,glGetUniformLocation(hud.shaderProgram,"sceneDepth"),7);
        glProgramUniform1i(hud.shaderProgram,glGetUniformLocation(hud.shaderProgram,"bodyDepth"),8);
        glGenSamplers(1,&rawDepth);
        glSamplerParameteri(rawDepth,GL_TEXTURE_COMPARE_MODE,GL_NONE);
        glSamplerParameteri(rawDepth,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glSamplerParameteri(rawDepth,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        std::ifstream in(dir+"glyphs.txt");
        int f,id; Glyph g{};
        while(in>>f>>id>>g.x>>g.y>>g.w>>g.h>>g.left>>g.top>>g.advance)
            glyphs[f*65536+id]=g;
        if(glyphs.size()<300) throw std::runtime_error("05: glyphs.txt missing or incomplete");
        int a,b,n;
        auto* img=stbi_load((dir+"hud.png").c_str(),&a,&b,&n,1);
        if(!img || a!=2048 || b!=1024) {stbi_image_free(img);throw std::runtime_error("05: check hud.png");}
        glActiveTexture(GL_TEXTURE0);glGenTextures(1,&atlas);glBindTexture(GL_TEXTURE_2D,atlas);
        glTexImage2D(GL_TEXTURE_2D,0,GL_R8,a,b,0,GL_RED,GL_UNSIGNED_BYTE,img);
        stbi_image_free(img);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glBindTexture(GL_TEXTURE_2D,0);
        glGenVertexArrays(1,&vao);glBindVertexArray(vao);
        glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
        for(int i=0;i<3;i++) {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i,i==2?4:2,GL_FLOAT,GL_FALSE,sizeof(Vertex2),
                reinterpret_cast<void*>(sizeof(float)*2*i));
        }
        glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
    }
    GLuint program() const { return world.shaderProgram; }

    void casters(ShadowMaps& maps,const Shift& s) {
        if(s.playingRecord()) maps.add(obj[Record],glm::translate(M(1),Shift::platter),ShadowMaps::Interior);
        visitDrops(s,[&](int id,const M& m,float) {
            maps.add(obj[id],m,s.lift.surface()?ShadowMaps::Interior|ShadowMaps::Street:ShadowMaps::Interior);
        });
        visit(s,[&](int id,V p=V(0.f),int pass=0,float=0.f) {
            if(pass==1) return;
            maps.add(obj[id],glm::translate(M(1.f),p),ShadowMaps::Interior);
        });
    }
    void drawWorld(const Shift& s,const M& view,const M& projection,int level,V fogColor,float fogDensity,const RenderView& camera) {
        if(level<station::firstLevel) return;
        matrices(glm::translate(view,V(0,-s.lift.depth,0)),projection);
        glUniform1i(cabin,!s.lift.surface());
        const auto a=Shift::bounds(Shift::MedicineA).center,b=Shift::bounds(Shift::MedicineB).center;
        glUniform4f(bottles,s.picked[0]?-100.f:a.x,a.z,s.picked[1]?-100.f:b.x,b.z);
        glUniform1f(ride,s.lift.phase==Descent::Travel?s.lift.elapsed:0.f);
        glUniform1i(light,s.beamOn());glUniform3fv(fog,1,glm::value_ptr(fogColor));glUniform1f(density,fogDensity);
        if(s.playingRecord()) {
            // The round silhouette stays fixed in the shadow map while the label turns.
            const M turn=glm::rotate(glm::translate(M(1),Shift::platter),-3.4906585f*s.time,V(0,1,0));
            putModel(Record,turn,0,0);
        }
        visitDrops(s,[&](int id,const M& m,float glow) {
            if(camera.visible(obj[id].bounds().transformed(m))) putModel(id,m,0,glow);
        });
        visit(s,[&](int id,V p=V(0.f),int pass=0,float glow=0.f) {
            auto box=obj[id].bounds();
            box.center+=p;
            if(camera.visible(box)) put(id,p,pass,glow);
        });
    }
private:
    template<class Place> void visitDrops(const Shift& s,Place place) {
        for(int i=0;i<Shift::EndTargets;i++) {
            const auto target=Shift::Target(i);
            if(!s.visibleDrop(target)) continue;
            M pose=s.drops[i].pose();
            if(mesh(i)==Medicine) pose=glm::translate(pose,V(0,-.089f,0));
            place(mesh(i),pose,s.focus==target?.86f:.18f);
        }
    }
    template<class Place> void visit(const Shift& s,Place place) {
        place(Annex);
        for(auto r:station::cases)
            if(s.lift.surface() || r.z>9.f) place(Case,{r.x,station::floorY,r.z});
        place(Case,{18.93f,1.01f,11.14f});
        auto d=station::service(s.slide);
        place(Door,{d.x,0.f,d.z});
        place(Screens,V(0),1);
        if(s.inBrickRoom()) {
            place(Clock,{22.346f,1.086f,-1.38f},4,s.time);
            for(auto id:{Shift::BrickCells,Shift::Vinyl,Shift::BrickKey})
                if(s.present(id)) place(mesh(id),Shift::bounds(id).center,0,s.focus==id?.60f:.06f);
        }
        if(s.lift.inB6() && s.lift.phase!=Descent::Travel) {
            for(int i=0;i<3;++i) {
                auto d=Quest07::desks[i];
                V where(d.x,station::floorY,d.z);
                place(Desk,where);
                place(SignA+i,where,3);
            }
            for(int i=0;i<s.quest.installed;++i)
                place(Led,{24.31f+.201f*(i-1),1.565f,-15.779f},3);
        }
        for(int i=Shift::FuseA;i<Shift::MedicineA;++i) {
            auto id=static_cast<Shift::Target>(i);
            if(!s.present(id) || (s.lift.phase==Descent::Travel && id!=Shift::Slip2)) continue;
            place(mesh(id),Shift::bounds(id).center,0,s.focus==id?.68f:.09f);
        }
        if(!s.lift.surface()) return;
        place(s.closed?ClosedTill:OpenTill,V(0),1);
        place(s.lift.unlocked()?Granted:Locked,V(0),1);
        for(int i=0;i<3;i++) {
            auto id=static_cast<Shift::Target>(i);
            if(s.present(id)) place(i,Shift::bounds(id).center,0,s.focus==id?.75f:.12f);
        }
    }
public:
    void drawMenu(const Menu& menu,int widthPx,int heightPx,float progress=0,const char* stage="") {
        if(widthPx<=0 || heightPx<=0) return;
        scale=glm::min(widthPx/1280.f,heightPx/720.f);
        w=widthPx/scale;
        h=heightPx/scale;
        vertices.clear();
        const float ox=(w-1280)*.5f,oy=(h-720)*.5f;
        const Color gold{1.f,.56f,.103f,1}, charcoal{.005f,.008f,.009f,1};
        const bool loading=menu.page==Menu::Loading;
        // A negative atlas coordinate selects the menu backdrop in hud.frag.
        const float backdrop=menu.home()?.33f:menu.page==Menu::Controls?.77f:.58f;
        rect(0,0,w,h,{backdrop,loading?1.f:0.f,float(glfwGetTime()),1},-4096,0,2048,1024);
        const auto first=vertices.size();
        if(menu.home() || loading) {
            const float x=88;
            // Small supermarket barcode above the wordmark.
            float bar=x;
            for(int n:{2,1,1,3,2,4,1,1,2,3,1,4,1,1,3,2,1,4,2,1,3}) {
                rect(bar,90,n*1.35f,19,gold);
                bar+=n*1.35f+2;
            }
            text(bar+14,105,16,"N I G H T   S H I F T",gold,1);
            if(menu.page==Menu::Pause) text(x-5,215,100,"PAUSED",paper);
            else {
                float len=text(x-6,218,122,"AISLE",paper);
                text(x+len+8,218,122,"0",gold);
            }
            if(loading) {
                text(x,552,22,stage,paper);
                const auto percent=std::to_string(int(progress*100+.5f))+"%";
                text(1192-width(20,percent,1),552,20,percent,gold,1);
                rect(x,577,1104,6,edge);
                rect(x,577,1104*progress,6,gold);
            }
        } else {
            text(101,83,17,"AISLE 0     /     NIGHT SHIFT",gold,1);
            text(98,143,50,menu.heading(),paper);
            if(menu.confirmation()) {
                const char* warning=menu.page==Menu::ConfirmLoad?
                    "Start at the crossing with your last saved progress.":
                    menu.page==Menu::ConfirmNew?"Begin a new shift at the crossing.":"Close AISLE 0 and return to the desktop.";
                text(100,211,21,warning,paper);
                if(menu.session) text(100,246,18,"Unsaved progress will be lost.",gold);
            }
            if(menu.page==Menu::Controls) {
                const char* bindings[][2]={{"W A S D","Move"},{"MOUSE","Look"},{"SHIFT","Sprint"},
                    {"CTRL","Crouch"},{"SPACE","Jump"},{"E / LMB","Interact / collect"},{"F","Flashlight"},
                    {"R","Replace batteries"},{"H","Take medicine"},{"TAB","Inventory"},{"J","Shift log"},
                    {"WHEEL","Zoom in / out"},{"MMB","Reset zoom"},{"G / RMB","Drop in inventory"},
                    {"ESC","Pause / back"},{"SHIFT + F5","Town detail"},{"F10","FPS / frame time"},{"F11","Fullscreen"}};
                int i=0;
                auto control=[&](const char* shortcut,const char* label,Color tint) {
                    const float x=100+510*(i/14),cy=173+27*(i%14);
                    key(x,cy,shortcut,tint,110);
                    text(x+130,cy+18,19,label,paper);
                    ++i;
                };
                for(const auto& b:bindings) control(b[0],b[1],gold);
                control("F1","Cinematic tour",mint);
                for(const auto& b:SceneView::bindings) {
                    if(b.key==GLFW_KEY_F8) {
                        control("F6","Toggle textures",mint);
                        control("F7","Shadow map",mint);
                    }
                    control(b.shortcut,b.label,mint);
                }
            }
        }
        for(int i=0;i<int(menu.rows.size());i++) {
            const auto& row=menu.rows[i];
            const float x=menu.left(),y=menu.y(i),right=x+menu.span();
            const bool focus=i==menu.selected;
            const Color tint=focus?charcoal:row.enabled?paper:Color(.21f,.235f,.24f,1);
            if(focus) rect(x,y,menu.span(),menu.pitch()-5,gold);
            else if(!menu.home()) rect(x,y,menu.span(),menu.pitch()-5,{.006f,.012f,.018f,.84f});
            text(x+19,y+(menu.home()?32:33),menu.home()?24:21,row.label,tint);
            if(!row.value.empty()) {
                if(row.slider) {
                    const float t=float(*row.slider-row.minimum)/(row.maximum-row.minimum);
                    rect(Menu::sliderX,y+24,Menu::sliderW,4,focus?Color(.55f,.26f,.052f,1):edge);
                    rect(Menu::sliderX,y+24,t*Menu::sliderW,4,focus?charcoal:gold);
                    rect(Menu::sliderX+t*Menu::sliderW-3,y+17,6,18,focus?charcoal:gold);
                }
                text(right-173,y+33,21,"<",tint);
                text(right-25,y+33,21,">",tint);
                text(right-94-width(18,row.value,1)/2,y+32,18,row.value,tint,1);
            } else if(focus) text(right-37,y+32,24,">",tint);
        }
        if(!loading) {
            std::string note=menu.message;
            if(note.empty() && menu.page==Menu::Display) note="Apply to switch screen mode or resolution.";
            if(note.empty() && menu.page==Menu::Graphics)
                note="Shadows  "+std::to_string(GameSettings::shadowSizes[menu.options.quality])+
                     " px    /    Object detail  "+GameSettings::presets[menu.options.quality];
            if(note.empty() && menu.page==Menu::Post)
                note=menu.options.postProcessing?"Changes apply immediately to the scene.":"Enable visual effects to adjust these settings.";
            if(note.empty() && menu.page==Menu::Outdoors) {
                switch(menu.rows[menu.selected].action) {
                    case Menu::WeatherMode:note="Storm adds heavier rain, lightning and delayed thunder.";break;
                    case Menu::Lightning:note="Turn off flashes during storms while keeping thunder.";break;
                    case Menu::WeatherVolume:note="Adjust rain, wind and thunder together.";break;
                    default:note="Changes apply to the surface and are saved automatically.";break;
                }
            }
            if(note.empty() && menu.page==Menu::AdvancedPost) {
                switch(menu.rows[menu.selected].action) {
                    case Menu::Occlusion:note="Adds soft shadows where nearby surfaces meet.";break;
                    case Menu::Fxaa:note="Smooths high-contrast edges after tone mapping.";break;
                    case Menu::Grading:note="Blends color palettes as you move between rooms.";break;
                    case Menu::Aberration:note="Chromatic aberration separates colors near the screen edges.";break;
                    case Menu::Grain:note="Adds fine moving grain to the scene.";break;
                    default:break;
                }
            }
            if(note.empty() && menu.page==Menu::Main && menu.selected==1)
                note=menu.session?"Resume this shift.":"Continue from the last save.";
            if(note.empty() && menu.home() && menu.rows[menu.selected].action==Menu::Tour)
                note="F1   /   Explore eight shots with technical notes. Your shift stays paused.";
            if(!note.empty()) text(menu.left(),598,17,note,gold,2);
            const float x=menu.left();
            key(x,637,"ENTER",paper,65);
            text(x+78,655,16,"Select",paper);
            key(x+162,637,"ESC",paper,44);
            text(x+217,655,16,menu.page==Menu::Main?"Quit":menu.page==Menu::Pause?"Resume":"Back",paper);
            if(menu.page>=Menu::Display && menu.page<=Menu::Outdoors) {
                key(x+322,637,"<  >",paper,53);
                text(x+389,655,16,"Adjust",paper);
            }
        }
        for(size_t i=first;i<vertices.size();i++) {
            vertices[i].x+=ox;
            vertices[i].y+=oy;
        }
        flushHud();
    }
    void drawStats(const FrameStats& stats,int widthPx,int heightPx) {
        if(widthPx<=0 || heightPx<=0) return;
        scale=glm::min(widthPx/1280.f,heightPx/720.f);
        w=widthPx/scale;h=heightPx/scale;
        vertices.clear();
        const int tenths=int(stats.milliseconds*10.f+.5f);
        const auto label=std::to_string(stats.fps)+" FPS  /  "+
            std::to_string(tenths/10)+"."+std::to_string(tenths%10)+" ms";
        const float span=glm::max(162.f,width(16,label)+24.f);
        rect(w-30-span,80,span,36,ink);
        text(w-18-span,104,16,label,paper);
        flushHud();
    }
    void drawTour(const CinematicTour& tour,int widthPx,int heightPx,const SceneView& scene,
                  ShadowMaps::Preview preview) {
        if(widthPx<=0 || heightPx<=0) return;
        scale=glm::min(widthPx/1280.f,heightPx/720.f);w=widthPx/scale;h=heightPx/scale;
        vertices.clear();
        const Color blackBar(0,0,0,1);
        rect(0,0,w,64,blackBar);
        rect(0,h-82,w,82,blackBar);
        if(tour.notes) {
            const auto& shot=tour.shot();
            const auto number=std::to_string(tour.index+1);
            text(34,40,17,"AISLE 0    /    0"+number+"    /    "+Descent::labels[shot.floor],amber,1);
            const std::string status=tour.paused?"PAUSED":"CINEMATIC TOUR";
            text(w-34-width(16,status,1),40,16,status,mint,1);
            text(34,h-45,26,shot.title,paper);
            text(34,h-18,16,shot.detail,muted);
            const std::string command=tour.paused?"SPACE   Play":"SPACE   Pause";
            text(w-443,h-47,16,command+"     /     <  >   Shot     /     ESC   Exit",paper,1);
            text(w-443,h-20,15,"H   Hide notes     /     F2 - F9   Scene views",mint,1);
            rect(0,h-82,w,2,edge);
            rect(0,h-82,w*tour.progress(),2,amber);
        }
        const bool showDepth=inspection(scene,preview);
        if(tour.fade()>0) rect(0,0,w,h,{0,0,0,tour.fade()});
        flushHud(showDepth);
    }
    void drawHud(const Shift& s,const M& view,const M& projection,int level,int widthPx,int heightPx,float stamina,
                 const Immersion& effects,bool processing,const SceneView& scene={},
                 ShadowMaps::Preview preview={}) {
        if(widthPx<=0 || heightPx<=0) return;
        if(s.smiler.obscured() && !s.paused() && !s.inventoryOpen) return;
        scale=glm::min(widthPx/1280.f,heightPx/720.f);w=widthPx/scale;h=heightPx/scale;
        vertices.clear();
        const Bag bag=s.inventory();
        bool showDepth=false;
        if(s.quest.debrief) ending(s);
        else if(s.quest.journal) journal(s);
        else if(s.lift.panelOpen()) liftPanel(s);
        else if(s.inventoryOpen) inventory(s,bag);
        else {
            if(!s.hunter.caught) {
                collect(effects,projection);
                if(!processing && effects.edge()>.001f)
                    rect(0,0,w,h,{.026f,.0009f,.001f,effects.edge()},-5*2048,-1024,4096,2048);
            }
            play(s,view,projection,level>=station::firstLevel,stamina);
            showDepth=inspection(scene,preview);
            const float fade=effects.fade(s);
            if(fade>0) rect(0,0,w,h,{0,0,0,fade});
        }
        flushHud(showDepth);
        if(s.inventoryOpen) {inspect(bag);glViewport(0,0,widthPx,heightPx);}
    }
private:
    bool inspection(const SceneView& scene,ShadowMaps::Preview preview) {
        bool showDepth=false;
        if(scene.mode!=SceneView::Solid || !scene.textures) {
            const auto& binding=SceneView::bindings[scene.mode];
            const std::string line=scene.mode==SceneView::Solid ? "F6  Textures off     /     F2  Solid" :
                std::string(binding.shortcut)+"  "+binding.label+"     /     F2  Solid";
            const float span=width(16,line)+32;
            rect((w-span)*.5f,30,span,38,ink);
            text((w-span)*.5f+16,55,16,line,mint);
        }
        if(scene.shadowMap) {
            showDepth=preview.layer>=0;
            const float x=w-310;
            rect(x,126,280,showDepth?314:40,ink);
            const std::string source=!showDepth?"No light":preview.layer==17?"Flashlight":
                preview.layer==21?"Sun":preview.layer==16?"Lift":"Light "+std::to_string(preview.layer);
            text(x+12,152,16,"F7  Shadow map   /   "+source,mint);
            if(showDepth) {
                const Color info(float(preview.layer),float(preview.playerSlot),preview.nearPlane,preview.farPlane);
                rect(x+10,169,260,260,info,4096,1024,2048,-1024);
            }
        }
        return showDepth;
    }
    void flushHud(bool showDepth=false) {
        if(showDepth) { glBindSampler(7,rawDepth); glBindSampler(8,rawDepth); }
        glDisable(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        hud.useShaderProgram();glUniform2f(size,w,h);
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,atlas);
        glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);
        // Batch all text and panels into one buffer.
        glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex2),vertices.data(),GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(vertices.size()));
        if(showDepth) { glBindSampler(7,0); glBindSampler(8,0); }
        glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);glBindTexture(GL_TEXTURE_2D,0);
        glBlendFunc(GL_ONE,GL_ZERO);glDisable(GL_BLEND);
        glEnable(GL_CULL_FACE);glDepthMask(GL_TRUE);glEnable(GL_DEPTH_TEST);
    }
};
}
