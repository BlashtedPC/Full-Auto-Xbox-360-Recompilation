ticker::Time full_auto_ticker_time;
void ResetFullAutoTickerTiming() { full_auto_ticker_time.Hide(); }
void DrawFullAutoTicker(const ImGuiViewport& v, ImVec2 clock, float height, float scale,
                        bool verified_clear) {
  auto& timing = full_auto_ticker_time;
  const ImVec2 start{v.WorkPos.x + 16*scale, clock.y};
  const ImVec2 end{clock.x - 8*scale, clock.y + height};
  if (!verified_clear || !ticker::Fits(start.x,end.x,scale) || start.y < v.WorkPos.y ||
      end.y > v.WorkPos.y + v.WorkSize.y) { timing.Hide(); return; }
  static constexpr std::string_view facts[] = {
#if __has_include("full_auto_trivia.inc")
#include "full_auto_trivia.inc"
#endif
    {},
  };
  constexpr std::size_t count = sizeof(facts)/sizeof(facts[0])-1;
  if (count == 0) { timing.Hide(); return; }
  static std::time_t prior_second=-1;
  static int day=-1;
  const auto second=std::time(nullptr);
  if(second!=prior_second) {
    prior_second=second;
    std::tm local{};
    day=localtime_s(&local,&second)==0?local.tm_year*366+local.tm_yday:-1;
  }
  if(day<0){timing.Hide();return;}
  static int prior_day=-1;
  static std::size_t index=0;
  static const auto session_seed=static_cast<std::uint32_t>(
      std::chrono::steady_clock::now().time_since_epoch().count());
  static auto order=ticker::DailyOrder<count>(0);
  if(prior_day!=day){prior_day=day;order=ticker::DailyOrder<count>(session_seed^static_cast<std::uint32_t>(day));index=0;}
  struct Item {std::string_view prefix,text; float x,prefix_w,end;};
  static std::deque<Item> items;
  static float tail=0;
  static int queue_day=-1;
  if(queue_day!=day){queue_day=day;items.clear();tail=0;timing=ticker::Time{};}
  // A real clock: ImGui's time adds up frame deltas and drifts from what reaches the screen.
  timing.Update(std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
  auto* draw=ImGui::GetBackgroundDrawList();
  auto* semibold=GuideShell::SemiboldFont();
  auto* regular=GuideShell::RegularFont();
  const float size=11*scale;
  const float y=start.y+(height-size)*.5f;
  constexpr char title[]="FULL AUTO DAILY";
  const float title_x=start.x+9*scale;
  const float clip=title_x+semibold->CalcTextSizeA(size,FLT_MAX,0,title).x+11*scale;
  const float right=end.x-6*scale;
  if(right<=clip){timing.Hide();return;}
  while(!items.empty() && items.front().end<timing.distance)items.pop_front();
  while(tail<timing.distance+(right-clip)/scale){
    const bool feedback=timing.Feedback(index);
    const std::string_view prefix=feedback?"FEEDBACK":"FACT";
    const std::string_view text=feedback?ticker::kFeedbackText:facts[order[index++%std::max<std::size_t>(count,1)]];
    const float pw=semibold->CalcTextSizeA(11,FLT_MAX,0,prefix.data(),prefix.data()+prefix.size()).x;
    const float tw=regular->CalcTextSizeA(11,FLT_MAX,0,text.data(),text.data()+text.size()).x;
    const float end_at=tail+pw+8+tw;
    items.push_back({prefix,text,tail,pw,end_at});
    tail=end_at+42;
  }
  DrawUnoPanel(*draw,start,end,5*scale);
  guide_lang::AddText(*draw, semibold,size,{title_x,y},kPanelGold,title);
  draw->AddLine({clip-5*scale,start.y+4*scale},{clip-5*scale,end.y-4*scale},IM_COL32(209,154,79,105));
  draw->PushClipRect({clip,start.y},{right,end.y},true);
  for(const auto& i:items){
    const float x=clip+(i.x-timing.distance)*scale;
    // ImGui snaps text to whole pixels, which makes slow scrolling judder: put the fraction back.
    const auto scrolled=[&](ImFont* font,float at,ImU32 ink,std::string_view text){
      const int first=draw->VtxBuffer.Size;
      guide_lang::AddText(*draw, font,size,{at,y},ink,text.data(),text.data()+text.size());
      const float fraction=at-std::trunc(at);
      for(int v=first;v<draw->VtxBuffer.Size;++v)draw->VtxBuffer[v].pos.x+=fraction;
    };
    scrolled(semibold,x,kPanelGold,i.prefix);
    scrolled(regular,x+(i.prefix_w+8)*scale,kPanelCream,i.text);
  }
  draw->PopClipRect();
}
