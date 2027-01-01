#pragma once
#include <stdint.h>

enum class Language : uint8_t { Unset, English, Russian };
constexpr Language languageForKey(int index){
    return index==0 ? Language::English : Language::Russian;
}
// Values 1 and 2 are reserved for opening setup and resetting Wi-Fi.
constexpr unsigned languageRequest(Language lang){return 2+unsigned(lang);}
constexpr Language requestedLanguage(unsigned request){
    return request==languageRequest(Language::English)?Language::English:
           request==languageRequest(Language::Russian)?Language::Russian:Language::Unset;
}
struct Text {
    Language language;
    const char* operator()(const char* ru,const char* en) const {
        return language==Language::Russian ? ru : en;
    }
};
