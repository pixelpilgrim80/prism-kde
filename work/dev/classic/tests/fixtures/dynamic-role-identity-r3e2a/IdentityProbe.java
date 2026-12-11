package com.google.ux.material.libmonet.dynamiccolor;
import java.util.function.Function;
public class IdentityProbe {
static Function function(double value){return new Function(){public Object apply(Object scheme){return value;}};}
static DynamicColor role(String name,double value){DynamicColor c=new DynamicColor();c.name=name;c.tone=function(value);return c;}
static DynamicScheme scheme(int spec){DynamicScheme s=new DynamicScheme();s.specVersion=ColorSpec$SpecVersion.values()[spec];s.contrastLevel=0.;s.isDark=false;return s;}
static void emit(String key,boolean b){System.out.println(key+" "+(b?1:0));}
public static void main(String[] args){
 DynamicColor a=role("same",40),b=role("same",70),alias=a;DynamicScheme s=scheme(0),other=scheme(0),contextAlias=s;
 emit("same_name_distinct_instances",a!=b && a.name.equals(b.name));
 emit("same_name_distinct_definitions",a.tone!=b.tone && a.getTone(s)!=b.getTone(s));
 emit("role_alias_same_identity",alias==a);
 emit("context_alias_same_identity",contextAlias==s);
 emit("equal_context_values_distinct_instances",s!=other && !s.equals(other) && s.specVersion==other.specVersion && s.contrastLevel==other.contrastLevel && s.isDark==other.isDark);
 DynamicColor override=role("same",20);DynamicColor.Builder old=new DynamicColor.Builder();old.tone=function(10);
 DynamicColor$Builder$$ExternalSyntheticLambda0 select=new DynamicColor$Builder$$ExternalSyntheticLambda0(1);select.f$0=old;select.f$1=ColorSpec$SpecVersion.SPEC_2025;select.f$2=override;
 for(int spec=0;spec<3;spec++)System.out.println("version_"+new int[]{2021,2025,2026}[spec]+" "+(((Double)select.apply(scheme(spec)))==10.?"old":"new"));
 emit("absent_background",a.background==null);
 old.background=z->a;override.background=null;
 DynamicColor$Builder$$ExternalSyntheticLambda0 clear=new DynamicColor$Builder$$ExternalSyntheticLambda0(3);clear.f$0=old;clear.f$1=ColorSpec$SpecVersion.SPEC_2025;clear.f$2=override;
 emit("null_override_removes_background",clear.apply(scheme(0))==a && clear.apply(scheme(1))==null && clear.apply(scheme(2))==null);
 Function first=function(40),second=function(40);emit("distinct_callback_instances",first!=second);
 a.background=z->null;emit("callback_binding_not_absent",a.background!=null);
 System.out.println("OBS_same_name_java_tones "+Long.toUnsignedString(Double.doubleToRawLongBits(a.getTone(s)))+":"+Long.toUnsignedString(Double.doubleToRawLongBits(b.getTone(s))));
 System.out.println("OBS_present_callback_result_null "+(a.background.apply(s)==null));
}}
