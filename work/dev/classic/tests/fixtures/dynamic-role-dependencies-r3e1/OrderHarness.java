package com.google.ux.material.libmonet.dynamiccolor;
import java.util.*;
import java.util.function.*;
import com.google.ux.material.libmonet.palettes.TonalPalette;
public class OrderHarness {
static ArrayList<String> events=new ArrayList<>();static int budget=160;
static class Limit extends RuntimeException {}
public static void emit(String event){if(events.size()>=budget)throw new Limit();events.add(event);}
static DynamicScheme scheme(int spec){DynamicScheme s=new DynamicScheme();s.specVersion=ColorSpec$SpecVersion.values()[spec];s.platform=DynamicScheme.Platform.PHONE;return s;}
static DynamicColor role(String name,double tone){DynamicColor c=new DynamicColor();c.name=name;c.tone=s->{emit(name+".tone");return tone;};c.toneDeltaPair=s->{emit(name+".pair:null");return null;};return c;}
static Function bg(String name,DynamicColor c){return s->{emit(name+".background"+(c==null?":null":"->"+c.name));return c;};}
static Function curve(String name,double r){return s->{emit(name+".curve");return new ContrastCurve(r,r,r,r);};}
static ToneDeltaPair pair(DynamicColor a,DynamicColor b){ToneDeltaPair p=new ToneDeltaPair();p.roleA=a;p.roleB=b;p.delta=10;p.polarity=TonePolarity.NEARER;p.constraint=ToneDeltaPair.DeltaConstraint.EXACT;p.stayTogether=true;return p;}
static void run(String id,Supplier<String> action){events.clear();budget=id.contains("bounded_cycle")?24:160;String status="OK",result="";try{result=action.get();}catch(Limit e){status="HARNESS_LIMIT";}catch(NullPointerException e){status="NULL_POINTER";}
System.out.println(id+"\t"+status+"\t"+result+"\t"+String.join(",",events));}
static String tone(DynamicColor c,DynamicScheme s){return Long.toUnsignedString(Double.doubleToRawLongBits(c.getTone(s)));}
static DynamicColor root(String name,double t,DynamicColor b){DynamicColor c=role(name,t);c.background=bg(name,b);c.contrastCurve=curve(name,1);return c;}
public static void main(String[]args){
for(int spec=0;spec<3;spec++){final int v=spec;
 run("leaf_repeat_"+v,()->{DynamicScheme s=scheme(v);DynamicColor r=role("r",40);String a=tone(r,s);return a+":"+tone(r,s);});
 run("single_"+v,()->{DynamicScheme s=scheme(v);return tone(root("r",40,role("b",70)),s);});
 run("two_"+v,()->{DynamicScheme s=scheme(v);DynamicColor r=root("r",40,role("b",70)),c=role("c",20);r.secondBackground=z->{emit("r.second->c");return c;};return tone(r,s);});
 run("background_null_"+v,()->{DynamicColor r=root("r",40,null);return tone(r,scheme(v));});
 run("curve_null_"+v,()->{DynamicColor r=root("r",40,role("b",70));r.contrastCurve=z->{emit("r.curve:null");return null;};return tone(r,scheme(v));});
 run("curve_absent_"+v,()->{DynamicColor r=root("r",40,role("b",70));r.contrastCurve=null;return tone(r,scheme(v));});
 run("second_null_"+v,()->{DynamicColor r=root("r",40,role("b",70));r.secondBackground=z->{emit("r.second:null");return null;};return tone(r,scheme(v));});
 run("selector_light_"+v,()->{DynamicScheme s=scheme(v);DynamicColor r=role("r",40),b=role("light",80),c=role("dark",20);r.background=z->{boolean dark=((DynamicScheme)z).isDark;emit("r.select:"+(dark?"dark":"light"));return dark?c:b;};r.contrastCurve=curve("r",1);return tone(r,s);});
 run("selector_dark_"+v,()->{DynamicScheme s=scheme(v);s.isDark=true;DynamicColor r=role("r",40),b=role("light",80),c=role("dark",20);r.background=z->{boolean dark=((DynamicScheme)z).isDark;emit("r.select:"+(dark?"dark":"light"));return dark?c:b;};r.contrastCurve=curve("r",1);return tone(r,s);});
 run("changing_selector_"+v,()->{DynamicScheme s=scheme(v);DynamicColor r=role("r",40),a=role("a",0),b=role("b",20),c=role("c",100),d=role("d",40);int[] n={0};r.background=z->{DynamicColor picked=new DynamicColor[]{a,b,c}[n[0]++];emit("r.background->"+picked.name);return picked;};r.contrastCurve=curve("r",1);r.secondBackground=z->{emit("r.second->d");return d;};return tone(r,s);});
 run("base_tone_alias_"+v,()->{DynamicScheme s=scheme(v);DynamicColor r=role("r",40),b=root("b",20,role("c",90));r.tone=z->{emit("r.alias:base");return b.tone.apply(z);};return tone(r,s);});
 run("resolved_tone_alias_"+v,()->{DynamicScheme s=scheme(v);DynamicColor r=role("r",40),b=root("b",20,role("c",90));r.tone=z->{emit("r.alias:resolved");return b.getTone((DynamicScheme)z);};return tone(r,s);});
 run("pair_"+v,()->{DynamicScheme s=scheme(v);DynamicColor a=role("a",40),b=role("b",70),back=role("bg",10);ToneDeltaPair p=pair(a,b);a.toneDeltaPair=z->{emit("a.pair");return p;};a.background=bg("a",back);a.contrastCurve=curve("a",1);b.contrastCurve=curve("b",1);a.secondBackground=z->{throw new AssertionError("pair secondBackground read");};return tone(a,s);});
 run("pair_background_null_"+v,()->{DynamicColor a=role("a",40),b=role("b",70);ToneDeltaPair p=pair(a,b);a.toneDeltaPair=z->{emit("a.pair");return p;};a.background=bg("a",null);a.contrastCurve=curve("a",1);b.contrastCurve=curve("b",1);return tone(a,scheme(v));});
 run("pair_missing_curve_"+v,()->{DynamicColor a=role("a",40),b=role("b",70);ToneDeltaPair p=pair(a,b);a.toneDeltaPair=z->{emit("a.pair");return p;};a.background=bg("a",role("bg",0));a.contrastCurve=null;b.contrastCurve=curve("b",1);return tone(a,scheme(v));});
 run("mutual_pair_bounded_cycle_"+v,()->{DynamicColor a=role("a",40),b=role("b",70);ToneDeltaPair p=pair(a,b);a.toneDeltaPair=z->{emit("a.pair");return p;};b.toneDeltaPair=z->{emit("b.pair");return p;};return tone(a,scheme(v));});
 run("self_tone_bounded_cycle_"+v,()->{DynamicColor a=role("a",40);a.tone=z->{emit("a.self_tone");return a.getTone((DynamicScheme)z);};return tone(a,scheme(v));});
 run("missing_tone_"+v,()->{DynamicColor a=role("a",40);a.tone=null;return tone(a,scheme(v));});
 run("default_tone_"+v,()->{DynamicColor r=root("r",40,role("b",70));DynamicColor$$ExternalSyntheticLambda1 f=new DynamicColor$$ExternalSyntheticLambda1();f.f$0=r.background;r.tone=f;return tone(r,scheme(v));});
 run("default_tone_null_background_"+v,()->{DynamicColor r=root("r",40,null);DynamicColor$$ExternalSyntheticLambda1 f=new DynamicColor$$ExternalSyntheticLambda1();f.f$0=r.background;r.tone=f;return tone(r,scheme(v));});
 run("version_tone_"+v,()->{DynamicColor r=role("r",40),over=role("override",20);DynamicColor.Builder old=new DynamicColor.Builder();old.tone=z->{emit("legacy.tone");return 10.0;};DynamicColor$Builder$$ExternalSyntheticLambda0 f=new DynamicColor$Builder$$ExternalSyntheticLambda0(1);f.f$0=old;f.f$1=ColorSpec$SpecVersion.SPEC_2025;f.f$2=over;r.tone=f;return tone(r,scheme(v));});
 run("version_null_pair_"+v,()->{DynamicColor r=role("r",40),over=role("override",20);over.toneDeltaPair=null;DynamicColor.Builder old=new DynamicColor.Builder();old.toneDeltaPair=z->{emit("legacy.pair");return null;};DynamicColor$Builder$$ExternalSyntheticLambda0 f=new DynamicColor$Builder$$ExternalSyntheticLambda0(6);f.f$0=old;f.f$1=ColorSpec$SpecVersion.SPEC_2025;f.f$2=over;r.toneDeltaPair=f;return tone(r,scheme(v));});
 run("version_chroma_default_"+v,()->{DynamicColor over=role("override",20);DynamicColor.Builder old=new DynamicColor.Builder();DynamicColor$Builder$$ExternalSyntheticLambda0 f=new DynamicColor$Builder$$ExternalSyntheticLambda0(2);f.f$0=old;f.f$1=ColorSpec$SpecVersion.SPEC_2025;f.f$2=over;return Long.toUnsignedString(Double.doubleToRawLongBits((Double)f.apply(scheme(v))));});
 run("argb_cache_hit_"+v,()->{DynamicScheme s=scheme(v);DynamicColor r=role("r",40);r.palette=z->{emit("r.palette");return new TonalPalette();};r.opacity=z->{emit("r.opacity");return .5;};int a=r.getArgb(s),b=r.getArgb(s);tone(r,s);emit("cache.size:"+r.hctCache.size());return Integer.toUnsignedString(a)+":"+Integer.toUnsignedString(b);});
 run("argb_cache_identity_"+v,()->{DynamicColor r=role("r",40);r.palette=z->{emit("r.palette");return new TonalPalette();};r.getArgb(scheme(v));r.getArgb(scheme(v));emit("cache.size:"+r.hctCache.size());return "done";});
 run("argb_cache_threshold_"+v,()->{DynamicColor r=role("r",40);r.palette=z->{emit("r.palette");return new TonalPalette();};DynamicScheme first=null;for(int i=0;i<5;i++){DynamicScheme s=scheme(v);if(i==0)first=s;r.getArgb(s);emit("cache.size:"+r.hctCache.size());}r.getArgb(first);emit("cache.hit_at_five:"+r.hctCache.size());r.getArgb(scheme(v));emit("cache.size:"+r.hctCache.size());return "done";});
 run("argb_distinct_role_objects_"+v,()->{DynamicScheme s=scheme(v);DynamicColor a=role("same",40),b=role("same",40);Function pal=z->{emit("palette.property");return new TonalPalette();};a.palette=b.palette=pal;a.getArgb(s);b.getArgb(s);return a.hctCache.size()+":"+b.hctCache.size();});
 run("argb_chroma_multiplier_"+v,()->{DynamicColor r=role("r",40);r.palette=z->{emit("r.palette");return new TonalPalette();};r.chromaMultiplier=z->{emit("r.chromaMultiplier");return 2.0;};return Integer.toUnsignedString(r.getArgb(scheme(v)));});
}
for(double t:new double[]{57.0,Math.nextUp(57.0)}){final double x=t;
 run("original_selector26_"+Double.toHexString(t),()->{ColorSpec2026 catalog=new ColorSpec2026();catalog.roles.put("primaryFixed",role("fixed",x));catalog.roles.put("primaryFixedDim",role("dim",50));ColorSpec2026$$ExternalSyntheticLambda2 f=new ColorSpec2026$$ExternalSyntheticLambda2(12);f.f$0=catalog;DynamicColor selected=(DynamicColor)f.apply(scheme(2));emit("selected:"+selected.name);return selected.name;});}
for(DynamicScheme.Platform platform:DynamicScheme.Platform.values()){final DynamicScheme.Platform p=platform;
 run("original_pair26_"+p,()->{ColorSpec2026 catalog=new ColorSpec2026();catalog.roles.put("primaryContainer",role("container",70));catalog.roles.put("primary",role("primary",40));ColorSpec2026$$ExternalSyntheticLambda2 f=new ColorSpec2026$$ExternalSyntheticLambda2(22);f.f$0=catalog;DynamicScheme s=scheme(2);s.platform=p;ToneDeltaPair pair=(ToneDeltaPair)f.apply(s);if(pair==null){emit("pair:null");return "null";}emit("pair:"+pair.roleA.name+"/"+pair.roleB.name);return pair.constraint+":"+pair.delta;});}
}}
