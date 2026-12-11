#!/usr/bin/env node
const fs=require('fs'),vm=require('vm');
if(process.argv.length<4){console.error('Usage: node reference_roles_from_html.js HTML SEED...');process.exit(2);}
const html=fs.readFileSync(process.argv[2],'utf8');
const context=vm.createContext({
 document:{querySelector(id){const val={'#rmccMode':'all','#rmccSurfaces':'both','#rmccTile':'overlay','#contrastCriterion':'4.5'};return {value:val[id]||'4.5'};},addEventListener(){}},
});
const scripts=Array.from(html.matchAll(/<script>([^]*?)<\/script>/g),m=>m[1]);
for(const script of scripts)vm.runInContext(script,context);
const lab=context.MonetKDELab;
for(const seed of process.argv.slice(3))for(const dark of [false,true]){
 const scheme=lab.prepareForTest(seed,dark);
 for(const r of scheme.roles){
  console.log([seed.toUpperCase(),dark?'Dark':'Light',r.id,r.role,r.assignment?.hex||'-',r.assignment?.tone??'-',r.rmcc?.status||''].join('\t'));
 }
}
