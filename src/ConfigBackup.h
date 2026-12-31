#pragma once
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

namespace peek::configBackup {
namespace fs=std::filesystem;
inline constexpr size_t mainLimit=16384;
template<class Document> inline std::string encode(Document const& doc){
    auto bytes=doc.dump(4)+"\n";
    if(bytes.size()>mainLimit)bytes=doc.dump(2)+"\n";
    if(bytes.size()>mainLimit)bytes=doc.dump()+"\n";
    return bytes;
}

// The exact input bytes double as the expected version and the backup.
// In particular, retain comments, CRLF, unknown settings and any UTF-8 BOM.
inline bool read(fs::path const& path,std::string& bytes,size_t limit=mainLimit,bool missing=false)try{
    bytes.clear();
    std::error_code ec;
    auto status=fs::symlink_status(path,ec);
    if(status.type()==fs::file_type::not_found)
        return missing && (!ec || ec==std::errc::no_such_file_or_directory);
    if(ec || !fs::is_regular_file(status))return false;
    auto n=fs::file_size(path,ec);
    if(ec || !n || n>limit)return false;
    std::ifstream in(path,std::ios::binary);
    bytes.resize(size_t(n));
    return bool(in.read(bytes.data(),std::streamsize(n))) && in.peek()==EOF && !in.bad();
}catch(...){return false;}

namespace detail {
// Stage in the destination directory for same-volume replacement. Only
// remove a temporary file that this call successfully created exclusively.
struct Stage {
    fs::path file;
    bool owned=false;
    bool write(fs::path const& path,std::string const& data){
        file=path;
        file+="."+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".tmp";
#ifdef _WIN32
        FILE* out=nullptr;
        if(_wfopen_s(&out,file.c_str(),L"wbx")!=0)return false;
#else
        FILE* out=std::fopen(file.c_str(),"wbx");
#endif
        if(!out)return false;
        owned=true;
        auto n=std::fwrite(data.data(),1,data.size(),out);
        return std::fclose(out)==0 && n==data.size();
    }
    bool publish(fs::path const& path){
        std::error_code ec;
        fs::rename(file,path,ec);
        if(ec)return false;
        owned=false;
        return true;
    }
    ~Stage(){
        if(owned){std::error_code ec;fs::remove(file,ec);}
    }
};
}

// Call only after validating and editing the document. An empty previous
// string means first creation (preset slots). Never truncate, rename away
// or delete the live file to make room for a replacement.
inline bool replace(fs::path const& path,std::string const& data,std::string const& previous,
                    size_t limit=mainLimit)try{
    if(path.empty() || data.empty() || data.size()>limit || previous.size()>limit)return false;
    static std::mutex writes;
    std::lock_guard guard(writes);
    std::string current;
    auto unchanged=[&]{return read(path,current,limit,previous.empty()) && current==previous;};
    if(data==previous)return unchanged();
    detail::Stage next,copy;
    if(!next.write(path,data))return false;
    if(!previous.empty()){
        auto backup=path;
        backup+=".bak";
        std::error_code ec;
        auto status=fs::symlink_status(backup,ec);
        if(!fs::is_regular_file(status) && status.type()!=fs::file_type::not_found)return false;
        if(ec && ec!=std::errc::no_such_file_or_directory)return false;
        if(!copy.write(backup,previous) || !unchanged() || !copy.publish(backup))return false;
    }
    return unchanged() && next.publish(path);
}catch(...){return false;}
}
