#pragma once
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>

namespace peek {
// Negotiated per connection. No positions, inventory or permissions in a request.
// A fixed-size token survives both the binary and text transport unchanged.
struct PreviewStream {
    static constexpr size_t size=9, featureSize=size+16;
    static constexpr uint64_t known=(1ull<<52)-1;
    uint32_t revision=0;
    bool paused=false;
    // Only a peer that advertised the extension can receive an 'h' request.
    // Responses retain their original revision prefix on both transports.
    bool vitals=false,extras=false;
    uint64_t features=0;
    // 'w' uses the same mask and revision token. Negotiate the larger
    // row budget separately so a 2.0 peer can continue using 'x'.
    bool wide=false,pulses=false;
    bool active()const{return revision!=0;}
    std::string token()const{
        if(!active())return {};
        std::string s(size,paused?'-':'+');
        for(unsigned i=0;i<8;++i)s[8-i]="0123456789abcdef"[(revision>>(4*i))&15];
        return s;
    }
    std::string advance(bool enabled){
        if(!++revision)++revision;
        paused=!enabled;
        auto request=token();
        if(extras && enabled){
            request[0]=pulses?'p':wide?'w':'x';
            for(int i=15;i>=0;--i)request.push_back("0123456789abcdef"[((features&known)>>(4*i))&15]);
        }else if(vitals && enabled)request[0]='h';
        return request;
    }
    // Server: reject stale/duplicate commands, including across counter rollover.
    bool apply(std::string_view s){
        uint64_t enabled=0;
        bool extended=s.size()==featureSize && (s.front()=='x'||s.front()=='w'||s.front()=='p');
        if(extended){
            auto tail=s.data()+featureSize;
            auto flags=std::from_chars(s.data()+size,tail,enabled,16);
            if(flags.ec!=std::errc{} || flags.ptr!=tail || (enabled&~known))return false;
        }else if(s.size()!=size || (s.front()!='+' && s.front()!='-' && s.front()!='h'))return false;
        uint32_t n=0;
        auto end=s.data()+size;
        auto read=std::from_chars(s.data()+1,end,n,16);
        if(read.ec!=std::errc{} || read.ptr!=end || !n || n==revision ||
           (revision && uint32_t(n-revision)>=0x80000000u))return false;
        revision=n;paused=s.front()=='-';vitals=extended || s.front()=='h';
        pulses=extended && s.front()=='p';
        extras=extended;features=enabled;wide=pulses || (extended && s.front()=='w');
        return true;
    }
    bool consume(std::string_view& payload)const{
        if(!active())return true;
        if(paused || payload.size()<=size || payload.front()!='+')return false;
        uint32_t n=0;
        auto end=payload.data()+size;
        auto read=std::from_chars(payload.data()+1,end,n,16);
        if(read.ec!=std::errc{} || read.ptr!=end || n!=revision)return false;
        payload.remove_prefix(size);
        return true;
    }
};
} // namespace peek
