#include "fa_linear_cf_policy.h"
#include <array>
#include <cstdio>
using fa_linear_cf::Op;
int main(){
 unsigned cases=0,allowed=0;
 for(unsigned n=0,power=1;n<=8;++n,power*=5){
  for(unsigned encoded=0;encoded<power;++encoded){
   auto x=encoded;std::array<Op,8> seq{};unsigned ends=0;int end=-1;bool bad=false;
   fa_linear_cf::State state;
   for(unsigned i=0;i<n;++i){seq[i]=static_cast<Op>(x%5);x/=5;state.Step(seq[i]);if(seq[i]==Op::End){++ends;end=int(i);}if(seq[i]==Op::Unsupported)bad=true;}
   if(end>=0)for(unsigned i=unsigned(end)+1;i<n;++i)if(seq[i]!=Op::Nop)bad=true;
   const bool expected=ends==1&&!bad;
   ++cases;allowed+=expected;
   if(state.Eligible()!=expected)return 1;
  }
 }
 std::printf("PASS %u independent sequences, %u eligible\n",cases,allowed);
}
