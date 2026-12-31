{
const $=s=>document.querySelector(s),$$=s=>[...document.querySelectorAll(s)];
let es=false;
const t=(en,sp)=>es?sp:en;

// Ventanas del carrusel
const V=[
 ['mixer','Mixer','Channel strips for the whole song','Las tiras de canal de toda la canción'],
 ['piano-roll','Piano Roll','MIDI notes, quantize and velocity','Notas MIDI, cuantizar y velocity'],
 ['flex-pitch','Flex Pitch','Every sung note, ready to retune','Cada nota cantada, lista para afinar'],
 ['step-sequencer','Step Sequencer','A 64-step pattern','Un patrón de 64 pasos'],
 ['browser','Browser','Instruments, effects and files','Instrumentos, efectos y archivos'],
 ['channel-eq','Channel EQ','Eight bands to drag','Ocho bandas para arrastrar'],
];
// Puntos sobre la captura de Tracks (1920 x 1032): x, y y esquina del recorte
const P=[
 [1005,58,960,22,'Display','Position, tempo, time signature and key','Pantalla','Posición, tempo, compás y tonalidad'],
 [315,232,290,196,'Track Stack','Group tracks and handle them as one','Track Stack','Agrupa pistas y trátalas como una'],
 [1235,365,1140,342,'Audio regions','Recordings with their waveform','Regiones de audio','Grabaciones con su forma de onda'],
 [900,452,732,430,'MIDI regions','Notes you can see from Tracks','Regiones MIDI','Las notas se ven desde Tracks'],
 [40,850,0,800,'Channel strip','Volume and pan of the selected track','Tira de canal','Volumen y pan de la pista elegida'],
];
const N=[['58 plug-ins included','58 plug-ins incluidos'],['Edowave SST-282','Edowave SST-282'],['Logic projects in tune','Proyectos de Logic afinados'],['Bounce and Export','Bounce y Export'],['MIDI files','Archivos MIDI']];

function dibujar(){
 $('#carril').innerHTML=V.map(([f,n,a,b])=>`<button data-win="${f}"><img src="img/${f}-detalle.webp" alt="" width="576" height="432"><b>${n}</b><span>${t(a,b)}</span></button>`).join('');
 $$('.foto button').forEach(e=>e.remove());
 $('.foto').insertAdjacentHTML('beforeend',P.map((p,i)=>`<button data-p="${i}" aria-label="${t(p[4],p[6])}" style="left:${p[0]/19.2}%;top:${p[1]/10.32}%"></button>`).join(''));
 $('.lista').innerHTML=P.map((p,i)=>`<button data-p="${i}"><i style="background-position:-${p[2]}px -${p[3]}px"></i><span><b>${t(p[4],p[6])}</b>${t(p[5],p[7])}</span></button>`).join('');
 const una=N.map(n=>t(...n)+'&nbsp; // &nbsp;').join('');
 $('#cinta span').innerHTML=una.repeat(6);
}
function idioma(v){
 es=v;document.documentElement.lang=v?'es':'en';
 for(const[at,pr]of[['data-es','textContent'],['data-es-alt','alt'],['data-es-label','ariaLabel']])
  $$(`[${at}]`).forEach(e=>{e.en??={};e.en[pr]??=e[pr];e[pr]=v?e.getAttribute(at):e.en[pr]});
 const b=$('#idioma');b.textContent=v?'EN':'ES';b.lang=v?'en':'es';b.ariaLabel=v?'Switch to English':'Cambiar a español';
 dibujar();avance();
}
function avance(){const c=$('#carril'),a=c.clientWidth/c.scrollWidth;$('#avance i').style.transform=`translateX(${c.scrollLeft/c.scrollWidth*100}%) scaleX(${a})`}
function marcar(i){$$('[data-p]').forEach(e=>e.classList.toggle('on',e.dataset.p===i))}
function abrir(f){const v=V.find(x=>x[0]===f),d=$('#visor');d.querySelector('b').textContent=v[1];const m=d.querySelector('img');m.src=`img/${f}.webp`;m.alt=v[1];d.showModal()}

let g;try{g=localStorage.idioma}catch{}
idioma(g?g==='es':navigator.language.startsWith('es'));

$('#idioma').onclick=()=>{idioma(!es);try{localStorage.idioma=es?'es':'en'}catch{}};
$('#cerrar-aviso').onclick=()=>{$('#aviso').hidden=true;document.documentElement.style.setProperty('--aviso','0px')};
$('#discord button').onclick=()=>$('#discord').hidden=true;
$('#carril').addEventListener('scroll',avance,{passive:true});addEventListener('resize',avance);
document.addEventListener('click',e=>{
 const w=e.target.closest('[data-win]'),p=e.target.closest('[data-p]');
 if(w)abrir(w.dataset.win);
 if(p)marcar(p.dataset.p);
 if(e.target.closest('#menu a')||!e.target.closest('#menu'))$('#menu').open=false;
 if(e.target.id==='visor')e.target.close();
});
for(const x of['pointerover','focusin'])$('#tracks').addEventListener(x,e=>{const p=e.target.closest('[data-p]');if(p)marcar(p.dataset.p)});
$('#copiar').onclick=async e=>{const b=e.currentTarget;let ok=true;try{await navigator.clipboard.writeText($('#sha').textContent)}catch{ok=false;getSelection().selectAllChildren($('#sha'))}b.textContent=ok?t('Copied','Copiado'):t('Selected','Seleccionado');setTimeout(()=>b.textContent=t('Copy','Copiar'),1800)};
}
