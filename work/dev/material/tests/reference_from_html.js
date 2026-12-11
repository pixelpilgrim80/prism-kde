#!/usr/bin/env node
// Reference adapter for independently cross-checking the v0.9 HTML mathematical engine.
const fs=require('fs');
const vm=require('vm');
if(process.argv.length<4){console.error('Usage: node reference_from_html.js LAB_HTML SEED...');process.exit(2);}
const html=fs.readFileSync(process.argv[2],'utf8');
const scripts=Array.from(html.matchAll(/<script>([^]*?)<\/script>/g),m=>m[1]);
const script=scripts.find(s=>s.includes('root.MonetLab=api'));
if(!script)throw Error('MonetLab engine not found');
const ctx=vm.createContext({});vm.runInContext(script,ctx);
const E=ctx.MonetLab;
for(const seed of process.argv.slice(3)){
  const s=E.fromRgb(E.bytesFromHex(seed));
  for(const dark of [false,true]){
    const m=dark?'Dark':'Light';
    const pp=E.palettes(s.hue,dark);
    for(const p of pp)for(const t of [0,10,20,30,40,50,60,70,80,90,95,98,99,100])
      console.log([seed.toUpperCase(),m,p.id,t,E.toHex(E.toneColor(p,t))].join('\t'));
    for(const [id,hex] of [['google-blue-primary','#4285F4'],['google-purple-primary','#A142F4'],['google-red-primary','#EA4335'],['google-green-primary','#34A853'],['google-yellow-primary','#FBBC05']]){
      const h=E.fromRgb(E.bytesFromHex(hex)).hue;
      const p=E.palettes(h,dark)[0];
      for(const t of [0,10,20,30,40,50,60,70,80,90,95,98,99,100])
        console.log([seed.toUpperCase(),m,id,t,E.toHex(E.toneColor(p,t))].join('\t'));
    }
  }
}
