#pragma once
#ifdef _WIN32
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace full_auto::menu {
class CarKeyboardBadgeRasterizer {
 public:
  static constexpr int width=50,height=50;
  using Art=std::array<std::uint8_t,width*height*4>;
  CarKeyboardBadgeRasterizer(){
    Gdiplus::GdiplusStartupInput options{};
    if(Gdiplus::GdiplusStartup(&token_,&options,nullptr)!=Gdiplus::Ok)token_=0;
  }
  ~CarKeyboardBadgeRasterizer(){if(token_)Gdiplus::GdiplusShutdown(token_);}
  CarKeyboardBadgeRasterizer(const CarKeyboardBadgeRasterizer&)=delete;
  CarKeyboardBadgeRasterizer& operator=(const CarKeyboardBadgeRasterizer&)=delete;

  std::optional<Art> Draw(std::string_view actual) const {
    if(!token_||actual.empty()||actual.size()>27)return {};
    for(const char c:actual)
      if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||
          c==' '||c=='/'||c=='+'||c=='-'))return {};
    const auto cut=actual.find(" / ");
    std::array lines{actual.substr(0,cut),cut==std::string_view::npos?std::string_view{}:actual.substr(cut+3)};
    if(lines[0].empty()||(cut!=std::string_view::npos&&lines[1].empty()))return {};
    Gdiplus::Bitmap image(width,height,PixelFormat32bppARGB);
    if(image.GetLastStatus()!=Gdiplus::Ok)return {};
    {
      Gdiplus::Graphics g(&image);
      if(g.GetLastStatus()!=Gdiplus::Ok)return {};
      g.Clear(Gdiplus::Color(0,0,0,0));
      g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
      g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
      Gdiplus::SolidBrush plate(Gdiplus::Color(255,0,0,0));
      Gdiplus::Pen outline(Gdiplus::Color(255,255,255,255),2.4f);
      Gdiplus::SolidBrush title(Gdiplus::Color(255,255,255,255));
      // A square keycap, the same shape and font as the Guide's own key boxes.
      g.FillRectangle(&plate,2.f,2.f,46.f,46.f);
      g.DrawRectangle(&outline,2.f,2.f,46.f,46.f);
      const bool two=!lines[1].empty();
      Gdiplus::StringFormat center;
      center.SetAlignment(Gdiplus::StringAlignmentCenter);
      center.SetLineAlignment(Gdiplus::StringAlignmentCenter);
      center.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
      const Gdiplus::FontFamily segoe(L"Segoe UI Semibold");
      const auto* face=segoe.IsAvailable()?&segoe:Gdiplus::FontFamily::GenericSansSerif();
      if(!face)return {};
      for(unsigned i=0;i<(two?2u:1u);++i) {
        std::wstring word(lines[i].begin(),lines[i].end());
        if(word.empty())return {};
        const auto count=static_cast<INT>(word.size());
        const float top=!two?8.f:i?25.f:5.f;
        const float row=two?20.f:34.f;
        Gdiplus::RectF area(4.f,top,42.f,row);
        // GDI+ drops trailing characters when the whole label does not fit.
        // Measure it without the badge constraint, then shrink the whole label.
        bool drawn=false;
        for(float size=two?14.f:23.f;size>=3.f;size-=0.5f){
          Gdiplus::Font type(face,size,segoe.IsAvailable()?Gdiplus::FontStyleRegular:Gdiplus::FontStyleBold,Gdiplus::UnitPixel);
          if(type.GetLastStatus()!=Gdiplus::Ok)return {};
          Gdiplus::RectF measured;
          INT fitted=0,line_count=0;
          if(g.MeasureString(word.c_str(),count,&type,
              Gdiplus::RectF(0.f,0.f,256.f,64.f),&center,&measured,&fitted,&line_count)!=Gdiplus::Ok)return {};
          if(fitted!=count||line_count!=1||measured.Width>area.Width-2.f||measured.Height>row)continue;
          if(g.DrawString(word.c_str(),count,&type,area,&center,&title)!=Gdiplus::Ok)return {};
          drawn=true;break;
        }
        if(!drawn)return {};
      }
    }
    Gdiplus::BitmapData data{};const Gdiplus::Rect full(0,0,width,height);
    if(image.LockBits(&full,Gdiplus::ImageLockModeRead,PixelFormat32bppARGB,&data)!=Gdiplus::Ok)return {};
    if(!data.Scan0||data.Stride<width*4){image.UnlockBits(&data);return {};}
    Art rgba{};
    for(int y=0;y<height;++y) {
      const auto* row=static_cast<const std::uint8_t*>(data.Scan0)+y*data.Stride;
      for(int x=0;x<width;++x){
        auto* p=rgba.data()+(y*width+x)*4;
        p[0]=row[4*x+2];p[1]=row[4*x+1];p[2]=row[4*x];p[3]=row[4*x+3];
      }
    }
    if(image.UnlockBits(&data)!=Gdiplus::Ok)return {};
    return rgba;
  }
 private:
  ULONG_PTR token_{};
};
}
#endif

