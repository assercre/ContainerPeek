#pragma once
#include <array>
#include <string_view>
#include <cstdint>

namespace peek::loc {
enum class Lang : uint8_t { Chinese, English, Japanese, Korean, Vietnamese };
inline constexpr std::array<std::string_view,5> codes={"zh_CN","en_US","ja_JP","ko_KR","vi_VN"};
inline constexpr std::array<std::string_view,5> native={"简体中文","English","日本語","한국어","Tiếng Việt"};
inline Lang parse(std::string_view code){
    for(size_t i=0;i<codes.size();++i)if(codes[i]==code)return Lang(i);
    return Lang::Chinese;
}
struct Phrase {
    std::string_view key,zh,en,ja,ko,vi;
    constexpr std::string_view get(Lang lang) const{
        switch(lang){
        case Lang::English:return en;
        case Lang::Japanese:return ja;
        case Lang::Korean:return ko;
        case Lang::Vietnamese:return vi;
        default:return zh;
        }
    }
};
}
