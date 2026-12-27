#pragma once
#include "CameraRay.h"
#include <atomic>
#include <mutex>
class IClientInstance;

namespace peek::camera {
inline bool chooseInternal(int mode,bool lamium){
    return mode==1 || (mode==0 && !lamium);
}
struct Travel {
    double ahead{},right{},rise{};
    bool boost{};
};
// Integrate displacement only. Bedrock owns pitch, yaw, camera interpolation
// and projection. Even looking straight up, movement retains a stable heading.
struct FlightPath {
    Pose view{};
    Point start{};
    double x=0,z=1;
    bool face(Point f){
        double n=length(f);
        if(!std::isfinite(n) || std::abs(n-1.)>.001)return false;
        double h=std::hypot(f[0],f[2]);
        if(h>1.e-5){x=f[0]/h;z=f[2]/h;}
        view.forward=f;
        return true;
    }
    bool begin(Pose from){
        if(!valid(from))return false;
        view=from;start=from.eye;x=0;z=1;
        return face(from.forward);
    }
    Point delta()const{
        return {view.eye[0]-start[0],view.eye[1]-start[1],view.eye[2]-start[2]};
    }
    void advance(double dt,Travel key,int speed){
        if(!(key.ahead||key.right||key.rise))return;
        Point step{key.ahead*x-key.right*z,key.rise,key.ahead*z+key.right*x};
        double dist=std::clamp(dt,0.,.08)*std::clamp(speed,1,40)*(key.boost?3.:1.);
        double norm=length(step);
        if(norm<.002 || !std::isfinite(norm) || !std::isfinite(dist))return;
        auto next=view;
        for(int i=0;i<3;i++)next.eye[i]+=dist*step[i]/std::max(1.,norm);
        if(valid(next))view=next;
    }
};
// Identity tokens are never dereferenced here. The render and HID callbacks
// exchange values only. ECS access stays on the owning client thread.
class Flight {
    std::atomic<IClientInstance const*> owner=nullptr;
    mutable std::mutex lock;
    FlightPath path;
    Clock::time_point last{},sampled{};
    Travel keys{};
    bool live(IClientInstance const* client,Clock::time_point now)const{
        return active(client) && now>=last && now-last<std::chrono::milliseconds(900);
    }
public:
    bool enabled()const{return owner.load(std::memory_order_acquire)!=nullptr;}
    bool active(IClientInstance const* client)const{return client && client==owner.load(std::memory_order_acquire);}
    bool begin(IClientInstance const* client,Pose view,Clock::time_point now){
        std::lock_guard hold(lock);
        if(enabled() || !client || !path.begin(view))return false;
        last=now;sampled={};keys={};owner.store(client);
        return true;
    }
    bool stop(){
        if(!enabled())return false;
        std::lock_guard hold(lock);
        keys={};sampled={};
        return owner.exchange(nullptr)!=nullptr;
    }
    std::optional<Pose> pose(IClientInstance const* client)const{
        if(!active(client))return {};
        std::lock_guard hold(lock);
        return live(client,Clock::now())?std::optional{path.view}:std::nullopt;
    }
    bool observe(IClientInstance const* client,Point forward){
        if(!active(client))return false;
        std::lock_guard hold(lock);
        return live(client,Clock::now()) && path.face(forward);
    }
    bool input(IClientInstance const* client,Travel value,Clock::time_point now){
        if(!active(client))return false;
        std::lock_guard hold(lock);
        if(!live(client,now))return false;
        keys=value;sampled=now;
        return true;
    }
    std::optional<Point> update(IClientInstance const* client,int dim,int speed,bool inspecting,Clock::time_point now){
        std::lock_guard hold(lock);
        if(!live(client,now) || path.view.dim!=dim)return {};
        if(!inspecting && now-sampled<std::chrono::milliseconds(200))
            path.advance(std::chrono::duration<double>(now-last).count(),keys,speed);
        last=now;
        return path.delta();
    }
};
inline Flight flight;
inline std::optional<Pose> flightPose(IClientInstance const* owner){return flight.pose(owner);}
} // namespace peek::camera
