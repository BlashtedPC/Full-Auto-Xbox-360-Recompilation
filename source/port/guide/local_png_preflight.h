#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <optional>
#include <string_view>

namespace full_auto::mods {
struct LocalPngBounds {std::uint32_t width{},height{};};
inline constexpr auto kPngCrc=[] {
  std::array<std::uint32_t,256> table{};
  for(std::size_t i=0;i<table.size();++i) {
    auto c=static_cast<std::uint32_t>(i);
    for(unsigned bit=0;bit<8;++bit)c=(c>>1)^((c&1)?0xEDB88320u:0u);
    table[i]=c;
  }
  return table;
}();
inline std::uint32_t PreviewPngCrc(std::span<const std::uint8_t> bytes) noexcept {
  std::uint32_t c=0xffffffffu;
  for(const auto b:bytes)c=(c>>8)^kPngCrc[(c^b)&255u];
  return c^0xffffffffu;
}
inline std::optional<LocalPngBounds> ValidateLocalPng(std::span<const std::uint8_t> b) noexcept {
  constexpr std::array<std::uint8_t,8> signature{{137,'P','N','G',13,10,26,10}};
  constexpr std::size_t kMaxBytes=4u*1024*1024,kMaxChunks=4096;
  if(b.size()<57||b.size()>kMaxBytes)return {};
  for(std::size_t i=0;i<signature.size();++i)if(b[i]!=signature[i])return {};
  auto be=[&](std::size_t p) noexcept {
    return std::uint32_t(b[p])<<24|std::uint32_t(b[p+1])<<16|std::uint32_t(b[p+2])<<8|b[p+3];
  };
  const auto letters=[](std::string_view value) noexcept {
    for(const char c:value)if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')))return false;
    return value[2]>='A'&&value[2]<='Z';
  };
  enum class Following {before_pixels,inside_pixels,after_pixels};
  Following phase{Following::before_pixels};
  std::size_t pos=signature.size(),count=0,pixel_bytes=0;
  bool header=false,palette=false,transparent=false;
  std::uint8_t kind{};
  LocalPngBounds dims;
  while(pos<b.size()){
    if(++count>kMaxChunks||b.size()-pos<12)return {};
    const auto n=std::size_t(be(pos));
    if(n>b.size()-pos-12)return {};
    const std::string_view type(reinterpret_cast<const char*>(b.data()+pos+4),4);
    const auto data=pos+8,end=data+n;
    if(!letters(type)||PreviewPngCrc(b.subspan(pos+4,n+4))!=be(end))return {};
    if(!header&&type!="IHDR")return {};
    if(type=="IHDR"){
      if(header||n!=13)return {};
      dims={be(data),be(data+4)}; kind=b[data+9];
      if(!dims.width||!dims.height||dims.width>1024||dims.height>1024||
         b[data+8]!=8||(kind!=2&&kind!=6)||b[data+10]||b[data+11]||b[data+12])return {};
      header=true;
    }else if(type=="IDAT"){
      if(phase==Following::after_pixels)return {};
      phase=Following::inside_pixels;pixel_bytes+=n;
    }else if(type=="IEND"){
      if(n||!pixel_bytes||end+4!=b.size())return {};
      return dims;
    }else if(type=="PLTE"){
      if(palette||transparent||phase!=Following::before_pixels||!n||n>768||n%3)return {};
      palette=true;
    }else if(type=="tRNS"){
      if(transparent||kind!=2||phase!=Following::before_pixels||n!=6)return {};
      transparent=true;
    }else{
      // No animated or Apple-specific PNG streams; the Guide loads one
      // static image and never executes mod code. Unknown critical chunks
      // cannot be ignored. Standard ancillary metadata can still pass.
      if(type.front()<'a'||type=="acTL"||type=="fcTL"||type=="fdAT")return {};
      if(phase==Following::inside_pixels)phase=Following::after_pixels;
    }
    pos=end+4;
  }
  return {};
}
}
