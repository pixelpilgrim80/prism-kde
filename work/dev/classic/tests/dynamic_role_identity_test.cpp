#include "dynamic_role_identity.h"
#include <bit>
#include <cstdint>
#include <iostream>
#include <limits>
#include <type_traits>
using namespace monet::roles;
namespace {
constexpr auto v21=RoleSpec::spec_2021,v25=RoleSpec::spec_2025,v26=RoleSpec::spec_2026;
constexpr auto tone=RoleProperty::tone,bg=RoleProperty::background;
void check(bool b){if(!b)throw std::runtime_error("role identity assertion failed");}
template<class E,class F>void rejects(F f){bool caught=false;try{f();}catch(const E&){caught=true;}check(caught);}
PropertyBinding binding(std::string s){return {std::move(s),std::nullopt};}
RoleDefinition definition(std::string s){RoleDefinition d(false,"ruby.dynamic/shared");d.set_base(tone,binding(std::move(s)));return d;}
void comparable(){
 RoleRegistry registry;auto a=registry.register_role(10,definition("body.40"),"same"),b=registry.register_role(20,definition("body.70"),"same");
 auto c=SchemeContext::create(v21,{}),alias=c,other=SchemeContext::create(v21,{});
 auto a21=registry.definition(a).property(v21,tone),b21=registry.definition(b).property(v21,tone);
 std::cout<<"same_name_distinct_instances "<<(a!=b && a.diagnostic_name()==b.diagnostic_name())<<'\n';
 std::cout<<"same_name_distinct_definitions "<<(a21!=b21)<<'\n';
 std::cout<<"role_alias_same_identity "<<(registry.identity(10)==a)<<'\n';
 std::cout<<"context_alias_same_identity "<<(alias.identity()==c.identity())<<'\n';
 std::cout<<"equal_context_values_distinct_instances "<<(c.identity()!=other.identity() && c.spec()==other.spec() && c.data().contrast==other.data().contrast)<<'\n';
 RoleDefinition d;d.set_base(tone,binding("old"));d.set_override(v25,tone,binding("new"));
 std::cout<<"version_2021 "<<d.property(v21,tone)->identity_key<<'\n';
 std::cout<<"version_2025 "<<d.property(v25,tone)->identity_key<<'\n';
 std::cout<<"version_2026 "<<d.property(v26,tone)->identity_key<<'\n';
 std::cout<<"absent_background "<<(!d.property(v21,bg))<<'\n';
 d.set_base(bg,binding("old.background"));d.set_override(v25,bg,std::nullopt);
 std::cout<<"null_override_removes_background "<<(d.property(v21,bg).has_value() && !d.property(v25,bg) && !d.property(v26,bg))<<'\n';
 RoleDefinition closures;closures.set_base(tone,{PropertyBinding{"closure.instance1","same.body"}});closures.set_base(bg,{PropertyBinding{"closure.instance2","same.body"}});
 std::cout<<"distinct_callback_instances "<<(closures.property(v21,tone)!=closures.property(v21,bg))<<'\n';
 closures.set_base(bg,binding("callback.returning-null"));
 std::cout<<"callback_binding_not_absent "<<closures.property(v21,bg).has_value()<<'\n';
}
void test(const std::string& mode){
 RoleRegistry r;auto d=definition("initial");auto a=r.register_role(10,d,"same");
 if(mode=="same_name"){
  auto b=r.register_role(20,definition("other"),"same");check(a!=b);check(a.diagnostic_name()==b.diagnostic_name());
  check(r.definition(a).logical_role()==r.definition(b).logical_role());check(r.definition(a).property(v21,tone)!=r.definition(b).property(v21,tone));
 }else if(mode=="lookup"){
  auto alias=r.identity(10);check(alias==a);check(alias.instance_key()==10);check(alias.registry_token()==a.registry_token());
  check(r.definition(alias).property(v21,tone)->identity_key=="initial");
 }else if(mode=="missing"){
  rejects<UnknownRole>([&]{(void)r.identity(999);});check(r.size()==1);
 }else if(mode=="duplicate"){
  rejects<DuplicateRole>([&]{r.register_role(10,definition("replacement"),"other");});check(r.size()==1);check(r.definition(a).property(v21,tone)->identity_key=="initial");
 }else if(mode=="contexts"){
  SchemeData data{0xff123456,true,-0.0,"tonal_spot","phone","palette-r1"};
  auto c=SchemeContext::create(v25,data),other=SchemeContext::create(v25,data),alias=c;
  check(c.identity()!=other.identity());check(alias.identity()==c.identity());check(c.spec()==other.spec());
  check(std::bit_cast<std::uint64_t>(c.data().contrast)==0x8000000000000000ULL);
  data.palette_revision="changed";check(c.data().palette_revision=="palette-r1");
  SchemeContext surviving;{auto temporary=SchemeContext::create(v21,{});surviving=temporary;}check(surviving.valid());
 }else if(mode=="versions"){
  RoleDefinition versioned;versioned.set_base(tone,binding("21"));versioned.set_override(v26,tone,binding("26"));versioned.set_override(v25,tone,binding("25"));
  auto id=r.register_role(20,versioned);for(auto v:{v21,v25,v26}){
   auto c=SchemeContext::create(v,{});ResolutionRequest req(r,id,c);check(req.role()==id);check(r.definition(id).property(c.spec(),tone)->identity_key==std::to_string(static_cast<int>(v)).substr(2));
  }
 }else if(mode=="absent"){
  check(!r.definition(a).property(v21,bg));check(!r.definition(a).has_override(v25,bg));
  RoleDefinition x;x.set_base(bg,std::nullopt);check(!x.property(v26,bg));
 }else if(mode=="null_override"){
  d.set_base(bg,binding("background"));d.set_override(v25,bg,std::nullopt);
  check(d.has_override(v25,bg));check(d.property(v21,bg).has_value());check(!d.property(v25,bg));check(!d.property(v26,bg));
  d.set_override(v26,bg,binding("restored"));check(d.property(v26,bg)->identity_key=="restored");
 }else if(mode=="requests"){
  auto c=SchemeContext::create(v21,{});ResolutionRequest q(r,a,c,"request-a"),s(r,a,c,"request-b");
  check(q.role()==s.role());check(q.context().identity()==s.context().identity());check(q.diagnostic()!=s.diagnostic());
  auto copy=q;check(copy.diagnostic()==q.diagnostic());check(r.definition(a).property(v21,tone)->identity_key=="initial");
 }else if(mode=="stability"){
  const auto& ref=r.definition(a);d.set_base(tone,binding("mutated-draft"));
  for(std::uint64_t i=100;i<1100;++i)r.register_role(i,definition("other"));
  check(a==r.identity(10));check(ref.property(v21,tone)->identity_key=="initial");check(r.size()==1001);
  static_assert(!std::is_copy_constructible_v<RoleRegistry> && !std::is_move_constructible_v<RoleRegistry>);
 }else if(mode=="invalid"){
  rejects<InvalidRoleIdentity>([&]{r.register_role(0,d);});rejects<InvalidRoleIdentity>([&]{(void)r.identity(0);});
  rejects<InvalidRoleIdentity>([&]{(void)r.definition({});});RoleRegistry foreign;auto f=foreign.register_role(10,d);
  rejects<InvalidRoleIdentity>([&]{(void)r.definition(f);});auto context=SchemeContext::create(v21,{});
  rejects<InvalidRoleIdentity>([&]{ResolutionRequest q(r,f,context);});rejects<InvalidSchemeContext>([&]{ResolutionRequest q(r,a,{});});
  rejects<InvalidSchemeContext>([]{(void)SchemeContext{}.data();});rejects<InvalidSchemeContext>([]{(void)SchemeContext{}.identity();});
  rejects<std::invalid_argument>([]{(void)SchemeContext::create(static_cast<RoleSpec>(0),{});});
  rejects<std::invalid_argument>([&]{d.set_base(static_cast<RoleProperty>(99),binding("x"));});
  rejects<std::invalid_argument>([&]{d.set_override(static_cast<RoleSpec>(0),tone,std::nullopt);});
  rejects<std::invalid_argument>([&]{d.set_base(tone,binding(""));});
  RoleIdentity stale;{RoleRegistry temporary;stale=temporary.register_role(10,d);}RoleRegistry newer;newer.register_role(10,d);
  rejects<InvalidRoleIdentity>([&]{(void)newer.definition(stale);});
 }else if(mode=="order"){
  RoleRegistry x,y;auto p=definition("P"),q=definition("Q");
  x.register_role(20,q);x.register_role(10,p);y.register_role(10,p);y.register_role(20,q);
  for(auto key:{10ULL,20ULL}){auto xi=x.identity(key),yi=y.identity(key);check(xi.instance_key()==yi.instance_key());check(x.definition(xi).property(v21,tone)==y.definition(yi).property(v21,tone));}
 }else throw std::runtime_error("unknown structural test");
}
}
int main(int argc,char**argv){try{std::string mode=argc>1?argv[1]:"";if(mode=="comparable")comparable();else{test(mode);std::cout<<"PASS "<<mode<<'\n';}return 0;}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
