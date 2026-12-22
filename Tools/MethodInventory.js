// Inventory of the C++ methods of the game: size, loops, and the complexity of their own loops, guessed from what each loop
// runs over (calls are not followed: a method that calls a costly one still reads O(1)). A guide, not a proof.
//   node Tools/MethodInventory.js Docs/PERFORMANCES_METHODES.csv
// N creatures, C cells, S species, F foods, G genes, M modules, T traits, E environment factors, L layers, A creatures of a cell,
// V cells in sight, H events or records, I instances or slots, P vertices, w loop without a visible bound, k small constant.
const fs=require('fs'),path=require('path');const root='Source/evolution';const out=[];
const walk=d=>fs.readdirSync(d,{withFileTypes:true}).flatMap(e=>e.isDirectory()?walk(path.join(d,e.name)):[path.join(d,e.name)]);
const sym=(h,cls,file)=>{const H=h;
 if(/GetNeighbors|Neighbors|Neighbours/.test(H))return'6';
 if(/CellListStart|InCell|CellList/.test(H))return'A';
 if(/GetRings|\bSeen\b|Visible|VisionRings/.test(H))return'V';
 if(/\b(Creatures|NumAtStart|GetCreatures|Prepared|Members|Individuals|Population)\b/.test(H))return'N';
 if(/\b(Species|GetSpecies|SpeciesList|AllSpecies)\b/.test(H))return'S';
 if(/NumGenes|EvoMaxGenes|\bGenes\b|GeneScales/.test(H))return'G';
 if(/NumModules|\bModules\b|EvoMaxModules/.test(H))return'M';
 if(/NumTraits|\bTraits\b|EvoMaxTraits|Terms/.test(H))return'T';
 if(/\bFoods\b|EvoMaxFoods|LayerFoods|ExtractFoods|FoodResources|NumFoods/.test(H))return'F';
 if(/Factors|NumFactors|EvoMaxFactors/.test(H))return'E';
 if(/EvoLayerCount|NumLayers|Habitats/.test(H))return'L';
 if(/Events|History|Records|Entries/.test(H))return'H';
 if(/Grid->Num|\bCells\b|NumCells|GetNumCells|Altitude\.Num|\bCell\s*<\s*(N|Num|Last|Count)\b|int32 Cell\b/.test(H))return'C';
 if(/Slots|FirstRange|LastRange|Ranges|Instances|Slot\b/.test(H))return'I';
 if(/Vert|Triangle|Subdiv|Faces/.test(H))return'P';
 if(/while/.test(H))return'w';
 return'k';};
for(const f of walk(root).filter(f=>f.endsWith('.cpp'))){
 let s=fs.readFileSync(f,'utf8').replace(/\r/g,'');
 let t=s.replace(/\/\*[\s\S]*?\*\/|\/\/[^\n]*|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])'/g,m=>m.replace(/[^\n]/g,' '));
 const re=/^[A-Za-z_][^\n;{}()=]*?\b((?:[A-Za-z_]\w*::)+~?[A-Za-z_]\w*|(?:[A-Za-z_]\w*::)*operator\S+)\s*\(/gm;let m;
 while(m=re.exec(t)){
  let i=re.lastIndex,p=1;while(i<t.length&&p){if(t[i]==='(')p++;else if(t[i]===')')p--;i++;}
  let j=i,par=0;while(j<t.length&&!(par===0&&(t[j]==='{'||t[j]===';'))){if(t[j]==='(')par++;if(t[j]===')')par--;j++;}
  if(t[j]!=='{')continue;let b=1,k=j+1;while(k<t.length&&b){if(t[k]==='{')b++;else if(t[k]==='}')b--;k++;}
  const body=t.slice(j,k),name=m[1];const terms=new Set();const st=[];let pend=[],cur=[],loops=0;
  const tok=/\b(for|while|ParallelFor|Cells|ContainsByPredicate|IndexOfByPredicate|FindByPredicate|Sort|StableSort)\s*\(|[{};]/g;let q;
  while(q=tok.exec(body)){const c=q[0];
   if(q[1]){let a=tok.lastIndex,pp=1,z=a;while(z<body.length&&pp){if(body[z]==='(')pp++;else if(body[z]===')')pp--;z++;}
    const h=q[1]+' '+body.slice(a,z);
    if(q[1]==='for'||q[1]==='while'){loops++;const y=sym(h);pend.push(y);terms.add([...cur,...pend].join('·'));tok.lastIndex=z;}
    else if(q[1]==='ParallelFor'||q[1]==='Cells'){loops++;}
    else {const o=body.slice(Math.max(0,q.index-40),q.index);loops++;const y=sym(o);terms.add([...cur,...pend,y].join('·'));}
   }else if(c==='{'){st.push(cur.length);cur.push(...pend);pend=[];}else if(c==='}'){cur.length=st.pop()||0;}else if(c===';'){pend=[];}}
  const norm=x=>x.split('·').filter(y=>y!=='k'&&y!=='6').sort().join('·');
  let u=[...new Set([...terms].map(norm))].filter(x=>x);u=u.filter(x=>!u.some(y=>y!==x&&x.split('·').every(z=>y.split('·').includes(z))));
  out.push({f:path.relative(root,f).replace(/\\/g,'/'),line:s.slice(0,m.index).split('\n').length,name,lines:body.split('\n').length,loops,o:u.length?`O(${u.join(' + ')})`:loops?'O(k)':'O(1)'});
  re.lastIndex=k;
 }}
out.sort((a,b)=>a.f<b.f?-1:a.f>b.f?1:a.line-b.line);
fs.writeFileSync(process.argv[2],"\ufeffclasse;methode;complexite_propre;lignes;boucles;fichier;ligne\r\n"+out.map(o=>{const p=o.name.split("::"),m=p.pop();return [p.join("::"),m,o.o,o.lines,o.loops,o.f,o.line].join(";");}).join("\r\n")+"\r\n");
console.log(out.length+" methods");
