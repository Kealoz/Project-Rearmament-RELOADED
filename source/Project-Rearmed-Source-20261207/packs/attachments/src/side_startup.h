#pragma once
// A missing engine table is transient; incompatible code and a failed hook
// chain are terminal. Never replay a partially installed chain.
enum class SidePrerequisite { waiting, ready, incompatible };
struct SideStartup {
 enum class State { idle, pending, installed, failed };
 State state=State::idle;
 unsigned long long started=0,next=0;
 void begin(unsigned long long now){if(state==State::idle){state=State::pending;started=now;next=now;}}
 template<class Probe,class Install> bool step(unsigned long long now,Probe probe,Install install){
  if(state!=State::pending||now<next)return false;
  next=now+250;
  if(now-started>=90000){state=State::failed;return true;}
  const auto result=probe();
  if(result==SidePrerequisite::waiting)return false;
  state=result==SidePrerequisite::ready&&install()?State::installed:State::failed;
  return true;
 }
};
