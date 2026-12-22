import * as THREE from './three.module.js';
// MIKKA - Train to the Club | alles prozedural, Zeitraster = BPM
const Q = new URLSearchParams(location.search);
const W = +(Q.get('w')||1920), H = +(Q.get('h')||1080), SUB = +(Q.get('sub')||6);
const BPM = 130, BEAT = 60/BPM, BAR = BEAT*4;
const FPS = 25;
window.TOTAL = Math.round(16*BAR*FPS);

const cv = document.querySelector('canvas'); cv.width=W; cv.height=H;
const R = new THREE.WebGLRenderer({canvas:cv, antialias:false, preserveDrawingBuffer:true});
R.setPixelRatio(1); R.setSize(W,H,false); R.autoClear=false;
R.outputColorSpace = THREE.LinearSRGBColorSpace;

/* ---------- Texturen ---------- */
const canvas=(w,h,f)=>{const c=document.createElement('canvas');c.width=w;c.height=h;f(c.getContext('2d'),w,h);
  const t=new THREE.CanvasTexture(c);t.colorSpace=THREE.NoColorSpace;t.generateMipmaps=true;t.minFilter=THREE.LinearMipmapLinearFilter;return t;};
const FONT='"Inter Display","Inter",sans-serif';
const PX=8192/24, Y0=-0.75, YS=3.8;
const X=x=>(x+24)*PX, Y=y=>(YS-(y-Y0))*PX;
// R = weisse Folie, G = Fenster, B = Fugen
function livery(kind){return canvas(8192,Math.round(YS*PX),(g,w,h)=>{
  g.fillStyle='#000';g.fillRect(0,0,w,h);g.globalCompositeOperation='lighter';
  const rr=(x0,y0,x1,y1,r,c,stroke)=>{g.beginPath();g.roundRect(X(x0),Y(y1),(x1-x0)*PX,(y1-y0)*PX,r*PX);
    if(stroke){g.strokeStyle=c;g.lineWidth=stroke*PX;g.stroke();}else{g.fillStyle=c;g.fill();}};
  const doors= kind==='mikka'?[-3.4,-20.6]:[-22.7];
  // Fugen
  g.fillStyle='#0000c0';
  for(let x=-24;x<=0;x+=3) g.fillRect(X(x)-2,0,4,h);
  g.fillRect(0,Y(2.62),w,4); g.fillRect(0,Y(0.08),w,4);
  // Fenster
  const win=[];
  if(kind==='mikka'){win.push([-23.4,-21.7],[-19.5,-18.1],[-5.9,-4.5],[-2.3,-0.6]);}
  else for(let i=0;i<7;i++) win.push([-21.6+i*2.05,-19.8+i*2.05]);
  for(const [a,b] of win){rr(a,1.5,b,2.35,.14,'#00ff00');rr(a,1.5,b,2.35,.14,'#0000ff',.02);}
  for(const d of doors){rr(d-.68,0.06,d+.68,2.42,.08,'#0000ff',.03);
    g.fillStyle='#0000ff';g.fillRect(X(d)-3,Y(2.42),6,2.36*PX);
    rr(d-.55,1.05,d-.1,2.25,.1,'#00ff00');rr(d+.1,1.05,d+.55,2.25,.1,'#00ff00');}
  g.textBaseline='alphabetic';g.textAlign='center';
  const fit=(txt,cx,base,width,wt=900)=>{g.font=`${wt} 100px ${FONT}`;g.letterSpacing='-3px';
    const s=width*PX/g.measureText(txt).width*100;g.font=`${wt} ${s}px ${FONT}`;g.letterSpacing=(-.03*s)+'px';
    g.fillStyle='#ff0000';g.fillText(txt,X(cx),Y(base));g.letterSpacing='0px';};
  const badge=(cx,cy,bw)=>{const bh=bw*.42;rr(cx-bw/2,cy-bh/2,cx+bw/2,cy+bh/2,bh*.2,'#ff0000',bh*.1);
    g.font=`900 ${bh*.66*PX}px ${FONT}`;g.fillStyle='#ff0000';g.textBaseline='middle';g.fillText('MIKKA',X(cx),Y(cy-.02*bh));g.textBaseline='alphabetic';};
  if(kind==='mikka'){fit('MIKKA',-12,.3,11.4);badge(-22.5,.75,.95);badge(-1.45,.75,.95);}
  else {fit('TRAIN TO THE CLUB',-14.1,.32,14.9);}
});}
const texM=livery('mikka'), texT=livery('club');
// LED-Zielanzeige
const texLED=canvas(1024,128,(g,w,h)=>{const s=document.createElement('canvas');s.width=128;s.height=16;const q=s.getContext('2d');
  q.fillStyle='#fff';q.font=`700 13px "Inter"`;q.textAlign='center';q.textBaseline='middle';q.fillText('TRAIN TO THE CLUB',64,8.5,124);
  const d=q.getImageData(0,0,128,16).data;g.fillStyle='#000';g.fillRect(0,0,w,h);
  for(let y=0;y<16;y++)for(let x=0;x<128;x++){const a=d[(y*128+x)*4+3]/255;const v=a>.42?255:14;g.fillStyle=`rgb(${v},${v},${v})`;g.beginPath();g.arc(x*8+4,y*8+4,3.1,0,7);g.fill();}});
// Front: R Badge, G Scheibe, B Licht
const texF=canvas(1024,1024,(g,w)=>{const k=w/3.2,fx=z=>(1.6-z)*k,fy=y=>(2.5-y)*k;g.fillStyle='#000';g.fillRect(0,0,w,w);g.globalCompositeOperation='lighter';
  g.fillStyle='#0f0';g.beginPath();g.moveTo(fx(1.12),fy(1.32));g.quadraticCurveTo(fx(0),fy(1.12),fx(-1.12),fy(1.32));g.lineTo(fx(-.95),fy(2.3));g.quadraticCurveTo(fx(0),fy(2.5),fx(.95),fy(2.3));g.fill();
  g.fillStyle='#00f';for(const s of[-1,1]){g.beginPath();g.moveTo(fx(s*.62),fy(.36));g.lineTo(fx(s*1.2),fy(.6));g.lineTo(fx(s*1.2),fy(.74));g.lineTo(fx(s*.62),fy(.46));g.fill();}
  g.strokeStyle='#f00';g.lineWidth=.035*k;g.beginPath();g.roundRect(fx(.46),fy(.66),.92*k,.38*k,.07*k);g.stroke();
  g.fillStyle='#f00';g.font=`900 ${.235*k}px ${FONT}`;g.textAlign='center';g.textBaseline='middle';g.fillText('MIKKA',fx(0),fy(.465));});
// Silhouetten
const texP=canvas(2048,512,(g,w,h)=>{let s=7;const r=()=>(s=(s*16807)%2147483647)/2147483647;g.fillStyle='#000';g.fillRect(0,0,w,h);
  g.fillStyle=g.strokeStyle='#fff';g.lineCap=g.lineJoin='round';const m=h/2.6;
  for(let i=0;i<17;i++){const x=(i+.5+(r()-.5)*.6)*w/17,ht=(1.6+r()*.28)*m,y=h-ht,hd=.115*m,sw=(.2+r()*.05)*m,ln=(r()-.5)*.12*m;
    for(const o of[-w,0,w]){const c=x+o;g.beginPath();g.ellipse(c+ln,y+hd,hd*.82,hd*1.08,0,0,7);g.fill();
      g.lineWidth=.1*m;g.beginPath();g.moveTo(c+ln,y+hd);g.lineTo(c,y+.33*m);g.stroke();
      g.beginPath();g.moveTo(c-sw,y+.38*m);g.quadraticCurveTo(c,y+.22*m,c+sw,y+.38*m);g.quadraticCurveTo(c+sw*.8,y+.6*m,c+sw*.66,y+.82*m);g.lineTo(c-sw*.66,y+.82*m);g.quadraticCurveTo(c-sw*.8,y+.6*m,c-sw,y+.38*m);g.fill();
      for(const l of[-1,1]){g.lineWidth=.15*m;g.beginPath();g.moveTo(c+l*sw*.36,y+.86*m);g.lineTo(c+l*sw*.5+ln*.4,y+1.25*m);g.lineWidth=.12*m;g.lineTo(c+l*sw*.55,h);g.stroke();}}
    for(const sd of[-1,1]){const up=r();g.lineWidth=.062*m;for(const o of[-w,0,w]){const c=x+o;g.beginPath();g.moveTo(c+sd*sw*.9,y+.38*m);
      if(up>.55){g.lineTo(c+sd*(sw+.14*m),y+.2*m);g.lineTo(c+sd*(sw+(up-.8)*.5*m),y-.13*m);g.stroke();g.beginPath();g.arc(c+sd*(sw+(up-.8)*.5*m),y-.16*m,.05*m,0,7);g.fill();g.beginPath();g.moveTo(c+sd*sw,y+.4*m);}else{g.lineTo(c+sd*(sw+.1*m),y+.65*m);g.lineTo(c+sd*(sw-.05*m),y+.9*m);}g.stroke();}}}
});texP.wrapS=THREE.RepeatWrapping;
const texSign=canvas(1024,256,(g,w,h)=>{g.fillStyle='#000';g.fillRect(0,0,w,h);g.fillStyle='#fff';g.fillRect(0,0,w,10);g.fillRect(0,h-10,w,10);
  g.font=`800 170px ${FONT}`;g.textAlign='center';g.textBaseline='middle';g.fillText('CLUB  →',w/2,h/2+6);});

/* ---------- Shader ---------- */
const U={};for(const [k,v] of Object.entries({uT:0,uKick:0,uMode:0,uTx:0,uPow:1,uHead:1,uMir:0,uDoor:0,uParty:1,uOn:1e4,uStrobe:0,uLen:0,uTail:0}))U[k]={value:v};
U.uCam={value:new THREE.Vector3()};U.uRes={value:new THREE.Vector2(W,H)};U.tMir={value:null};U.tP={value:texP};U.tLED={value:texLED};U.tF={value:texF};U.tS={value:texSign};
const COMMON=`
precision highp float;precision highp int;
uniform float uT,uKick,uMode,uTx,uPow,uHead,uMir,uDoor,uParty,uOn,uStrobe,uLen,uTail;uniform vec3 uCam;uniform vec2 uRes;
#define SP 8.0
float h1(float n){return fract(sin(n*91.345)*47453.5453);}
float h2(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
float ns(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h2(i),h2(i+vec2(1,0)),f.x),mix(h2(i+vec2(0,1)),h2(i+vec2(1,1)),f.x),f.y);}
float fbm(vec2 p){float a=.5,s=0.;for(int i=0;i<4;i++){s+=a*ns(p);p=p*2.03+7.1;a*=.5;}return s;}
// Leuchtstoffroehre k: Mitte x=8k+4
float tubeI(float k){float r=h1(k+3.);float fl=1.;
  if(r>.82&&uMode<.5) fl=step(.45,h1(floor(uT*17.)+k*7.))*.9+.05;
  float on=smoothstep(0.,.1,uOn-(k*SP+4.));
  return uPow*fl*on;}
const vec3 TC=vec3(.86,.97,1.05);
const vec3 RED=vec3(1.,.035,.02);
vec3 party(){return mix(RED*1.1,vec3(1.,.96,.92)*1.6,uStrobe);}
vec3 diffuseL(vec3 p,vec3 n){vec3 s=vec3(0);float k0=floor(p.x/SP);
  for(int i=-1;i<=1;i++){float k=k0+float(i);float I=tubeI(k);
    for(int j=0;j<2;j++){vec3 c=vec3(clamp(p.x,k*SP+2.4,k*SP+5.6),4.25,j==0?2.7:8.2);vec3 L=c-p;float d2=dot(L,L)+.15;s+=TC*I*max(dot(n,L)/sqrt(d2),0.)*3.4/d2*(n.y<-.5?.10:1.)*(L.y<0.?.08:1.);}}
  // Scheinwerfer
  for(int j=-1;j<=1;j+=2){vec3 L=vec3(uTx-.6,.55,float(j)*.95)-p;float d=length(L);L/=d;float c=smoothstep(.72,.99,-L.x);s+=vec3(1.,.97,.9)*uHead*c*max(dot(n,L),0.)*60./(d*d+6.);
    vec3 M=vec3(uTx-uLen+.4,.55,float(j)*.95)-p;float e=length(M);M/=e;s+=RED*uTail*smoothstep(-.1,.9,M.x)*max(dot(n,M),0.)*26./(e*e+1.);}
  return s;}
float bx(float x,float h,float b){return 1.-smoothstep(h-b,h+b,abs(x));}
// Analytische Spiegelung der Lichtroehren
vec3 envL(vec3 p,vec3 r,float ro){vec3 s=vec3(0);
  if(r.y>.01){float t=(4.25-p.y)/r.y;if(t>0.&&t<70.){vec3 q=p+r*t;float k=floor(q.x/SP),b=.02+ro*t;float I=tubeI(k)*bx(q.x-k*SP-4.,1.6,b+.02);
    float e=.07/(.07+b);s+=TC*I*e*(bx(q.z-2.7,.07+b*.5,b)+bx(q.z-8.2,.07+b*.5,b))*13.;s+=vec3(.010,.012,.014)*uPow*exp(-t*.04);}}
  if(r.z>.01){float t=(11.9-p.z)/r.z;t=max(t,0.);vec3 q=p+r*t;float b=.05+ro*t;
    if(uMode>.5){float x=mod(q.x,SP)-4.;s+=TC*uPow*bx(x,1.5,b)*bx(q.y-2.3,.16+b*.4,b)*(.16/(.16+b))*7.;}
    if(q.y>-1.&&q.y<4.4)s+=vec3(.012,.014,.016)*uPow*(.6+.5*step(4.,mod(q.x,SP)));}
  return s;}
float fres(float c){return .045+.955*pow(clamp(1.-c,0.,1.),5.);}
`;
const VS=`varying vec3 vP,vN,vO;uniform float uMir;
void main(){vO=position;vec4 w=modelMatrix*vec4(position,1.);vP=w.xyz;vN=mat3(modelMatrix)*normal;if(uMir>.5)w.y=-w.y;gl_Position=projectionMatrix*viewMatrix*w;}`;
const mat=(fs,extra={})=>new THREE.ShaderMaterial({uniforms:{...U,...extra},vertexShader:VS,side:THREE.DoubleSide,
  fragmentShader:COMMON+`varying vec3 vP,vN,vO;`+fs});
const PRE=`if(uMir>.5&&vP.y<0.)discard;vec3 cam=uCam;if(uMir>.5)cam.y=-cam.y;vec3 V=normalize(vP-cam);vec3 N=normalize(vN);if(dot(N,V)>0.)N=-N;`;

const trainFS=`uniform sampler2D tL,tP,tLED,tF;uniform float uNose;
vec3 interior(vec3 o,vec3 d,float bright){ // o in Wagenkoordinaten
  vec3 c=vec3(0);vec3 P=party();
  float pulse=.35+.9*uKick;
  float zb=(-1.35-o.z)/d.z;vec3 q=o+d*zb;
  float cy=d.y>0.?(2.55-o.y)/d.y:(0.-o.y)/d.y;
  if(cy<zb){q=o+d*cy;c=d.y>0.?P*(.12+2.6*bx(q.z,.06,.03)*step(.35,fract(q.x*.5))):P*.05;}
  else c=P*(.22+.55*exp(-pow((q.y-1.5)/.6,2.)))*(.6+.6*ns(vec2(q.x*.7+uT*2.,1.)));
  c*=pulse;
  c+=P*.10*(ns(vec2(q.x*1.3-uT*1.5,q.y*1.5+uT*.4)));
  for(int i=1;i>=0;i--){float z=i==0?.55:-.45;float t=(z-o.z)/d.z;vec3 s=o+d*t;float bob=.05*sin(uT*6.28318*130./60.+(i==0?0.:1.6)+floor(s.x*1.4)*.0);
    vec2 uv=vec2(s.x/10.4+float(i)*.37,(s.y+bob-.05)/2.6);float m=(uv.y<1.&&uv.y>0.)?smoothstep(.35,.65,textureLod(tP,uv,1.).r):0.;
    c=mix(c,P*(i==0?.006:.05)*pulse,m);}
  return c*bright;}
void main(){${PRE}
  vec3 o=vO;vec2 uv=vec2((o.x+24.)/24.,(o.y+.75)/3.8);
  float side=step(0.3,abs(N.z));
  vec3 m=side>.5?texture2D(tL,vN.z>0.?uv:vec2(uv.x,uv.y)).rgb:vec3(0);
  float isF=0.;vec3 f=vec3(0);
  float xn=uNose>0.?o.x:-24.-o.x; // Abstand zur Spitze
  if(uNose!=0.&&xn>-6.){float w=smoothstep(.12,.3,abs(N.x));f=texture2D(tF,vec2((1.6-o.z*sign(uNose))/3.2,(o.y+.7)/3.2)).rgb;if(xn>-5.)m=vec3(0);if(o.y>1.&&xn<-4.6)f=vec3(0);}
  float dirt=fbm(vec2(o.x*.8,o.y*2.5));float streak=fbm(vec2(o.x*9.,o.y*.6));
  float paint=max(m.r,f.r);
  vec3 alb=mix(vec3(.011,.012,.013),vec3(.80,.81,.80)*(.86+.2*dirt),paint);
  alb*=1.-.7*m.b*(1.-paint*.5);alb*=mix(1.,.8+.3*streak,(1.-smoothstep(-.6,1.4,o.y)));
  float glass=max(m.g*(1.-paint),f.g);
  float ro=mix(.035+.05*dirt,.012,glass);ro=mix(ro,.1,paint*.7);
  vec3 r=reflect(V,N);float F=fres(dot(-V,N));
  vec3 c=vec3(0);
  float occ=smoothstep(-.9,.8,vP.y)*.8+.2;
  c+=alb*(1.-glass)*(diffuseL(vP,N)*occ+vec3(.03)*uPow);
  // Tuer offen
  float dd=1e3;
  ${'float d1=abs(o.x+DA),d2=abs(o.x+DB);dd=min(d1,d2);'}
  bool open=uDoor>.001&&dd<.66*uDoor&&o.y>.06&&o.y<2.38&&o.z>1.;
  if(open){vec3 q=o;q.z=1.4;vec3 dv=V;if(dv.z<0.)c=interior(q,dv,2.4);if(abs(dd-.66*uDoor)<.03)c=party()*1.5;}
  else{
    if(m.g*(1.-paint)>.02&&o.z>0.&&V.z<0.)c+=interior(vec3(o.x,o.y,1.4),normalize(vec3(V.x,V.y,V.z)),1.)*m.g*uParty*.9;
    vec3 E=envL(vP,r,ro);
    c+=E*F*mix(1.,.55,paint)*1.5;
  }
  // LED-Anzeige ueber der Tuer
  for(int i=0;i<2;i++){float cx=i==0?-DA:-DB;vec2 l=vec2((o.x-cx)/1.36+.5,(o.y-2.44)/.17);
    if(o.z>1.&&l.x>0.&&l.x<1.&&l.y>0.&&l.y<1.)c=vec3(1.,.42,.06)*pow(texture2D(tLED,l).r,1.4)*3.2+.002;}
  if(uNose>0.)c+=vec3(.9,.95,1.)*f.r*.42;
  // Licht an der Nase
  if(f.b>.02){vec3 hc=uNose>0.?vec3(1.,.97,.92)*uHead*26.:RED*uTail*14.;c+=hc*f.b;}
  if(vP.y<-.45)c*=.35;
  gl_FragColor=vec4(c,1.);}`;
const trainMat=(tL,nose,DA,DB)=>{const m=mat(trainFS.replaceAll('DA',DA.toFixed(2)).replaceAll('DB',DB.toFixed(2)),{tL:{value:tL},uNose:{value:nose}});return m;};

const concrete=`vec3 conc(vec3 p,vec3 n,out float ro){vec2 q=abs(n.y)>.5?p.xz:(abs(n.x)>.5?p.zy:p.xy);
  float a=fbm(q*1.1),b=fbm(q*vec2(6.,.7)+3.),g=ns(q*38.);
  vec2 pn=vec2(mod(q.x,4.),mod(q.y+.6,2.2));float seam=min(min(pn.x,4.-pn.x),min(pn.y,2.2-pn.y));
  float hole=length(vec2(abs(abs(pn.x-2.)-1.2),abs(abs(pn.y-1.1)-.55)));
  vec3 c=vec3(.30,.31,.315)*(.45+.75*a)*(.75+.4*b)*(.9+.2*g);c*=mix(.35,1.,smoothstep(.0,.03,seam));c*=mix(.3,1.,smoothstep(.03,.05,hole));ro=.35;return c;}`;
const wallMat=mat(concrete+`uniform sampler2D tS;void main(){${PRE}float ro;vec3 a=conc(vP,N,ro);
  a*=mix(.35,1.,smoothstep(-1.4,.6,vP.y));
  vec3 e=vec3(0);
  if(uMode<.5&&vP.z<-2.&&abs(N.z)>.5){float x=mod(vP.x,16.)-8.;vec2 uv=vec2(x/4.+.5,(vP.y-1.5)/1.);if(uv.x>0.&&uv.x<1.&&uv.y>0.&&uv.y<1.){float s=texture2D(tS,uv).r;a=vec3(.02);e=vec3(s)*.5*tubeI(floor(vP.x/SP));}}
  if(uMode>.5&&vP.z>11.&&abs(N.z)>.5){float x=mod(vP.x,SP)-4.;e+=TC*uPow*bx(x,1.5,.02)*bx(vP.y-2.3,.12,.01)*7.;}
  // Kabel
  if(uMode>.5&&vP.z<-2.){float y=vP.y-2.9;for(int i=0;i<4;i++){float d=abs(y-float(i)*.13);a=mix(vec3(.015),a,smoothstep(.03,.045,d));}}
  vec3 c=a*(diffuseL(vP,N)+.012*uPow)+e;c+=envL(vP,reflect(V,N),.3)*.02;gl_FragColor=vec4(c,1.);}`,{});
const bedMat=mat(`void main(){${PRE}float g=ns(vP.xz*16.)*.6+ns(vP.xz*41.)*.4;
  float sl=1.-smoothstep(.36,.42,abs(mod(vP.x,.65)-.325)*2.);vec3 a=vec3(.075)*(.25+1.3*g*g);
  float zt=min(abs(vP.z),abs(vP.z-6.2));if(zt<1.25&&mod(vP.x,.65)<.26)a=vec3(.12)*(.6+.5*fbm(vP.xz*vec2(3.,9.)));
  vec3 c=a*(diffuseL(vP,N)+.01*uPow);float under=(1.-smoothstep(uTx-1.,uTx+.5,vP.x))*step(uTx-uLen,vP.x)*(1.-smoothstep(1.1,1.9,abs(vP.z)));c*=1.-.85*under;gl_FragColor=vec4(c,1.);}`);
const railMat=mat(`void main(){${PRE}vec3 r=reflect(V,N);float top=step(.6,N.y);r=normalize(r+vec3(0,0,(ns(vP.xz*vec2(2.,60.))-.5)*.12));
  vec3 c=vec3(.05,.045,.04)*diffuseL(vP,N);c+=top*(envL(vP,r,.05)*.55);
  vec3 L=vec3(uTx,.55,0.)-vP;float d=length(L);c+=top*vec3(1.,.97,.9)*uHead*pow(max(dot(normalize(L),r),0.),90.)*9.;
  c+=top*RED*uTail*pow(max(dot(normalize(vec3(uTx-uLen,.55,0.)-vP),r),0.),60.)*5.;
  gl_FragColor=vec4(c,1.);}`);
const platMat=mat(concrete+`uniform sampler2D tMir;void main(){if(uMir>.5)discard;${PRE}float ro;vec3 a;
  vec2 q=vP.xz;float tile=min(min(mod(q.x,1.2),1.2-mod(q.x,1.2)),min(mod(q.y,1.2),1.2-mod(q.y,1.2)));
  float n=fbm(q*1.6),fine=ns(q*50.);a=vec3(.16)*(.5+.8*n)*(.85+.3*fine)*mix(.45,1.,smoothstep(.0,.012,tile));
  float line=bx(vP.z-2.35,.09,.006);a=mix(a,vec3(.72)*(.6+.5*n),line*smoothstep(.2,.45,n+fine*.12));
  if(abs(vP.z-2.95)<.3){float s=bx(mod(vP.z,.06)-.03,.014,.006);a*=.7+.7*s;}
  float wet=smoothstep(.36,.58,fbm(q*.55+11.));
  vec3 c=a*(1.-.45*wet)*(diffuseL(vP,N)+.01*uPow);
  if(N.y>.5){
    vec2 s=gl_FragCoord.xy/uRes;float F=fres(-V.y);float rough=mix(.055,.004,wet);vec3 m=vec3(0);
    float j=h2(gl_FragCoord.xy+fract(uT*31.)*97.);
    for(int i=0;i<7;i++){float t=(float(i)+j)/7.-.5;vec2 o=vec2((h2(gl_FragCoord.xy+float(i)*3.7)-.5)*.35,t)*rough*4.;o+=(vec2(ns(q*7.),ns(q*7.+40.))-.5)*.008*(1.-wet*.7);m+=min(texture2D(tMir,clamp(s+o,.002,.998)).rgb,vec3(5.));}
    c+=m/7.*mix(.10,.30,wet)*(.35+2.6*F)*(1.-line*.6);
    // Licht aus den Fenstern / Tueren
    float near=exp(-(vP.z-1.7)*.75);float xo=vP.x-uTx;if(xo<0.&&xo>-uLen){float cx=mod(xo,24.6)-24.6;float d=min(abs(cx+3.4+.0),abs(cx+20.6));
      c+=a*party()*(.3+uKick)*uParty*near*.5;c+=a*party()*(.4+uKick)*uDoor*exp(-(vP.z-1.7)*.35)*(1.-smoothstep(.5,.72+max(vP.z-1.7,0.)*.35,d))*5.;}
  }gl_FragColor=vec4(c,1.);}`);
const tubeMat=mat(`void main(){${PRE}gl_FragColor=vec4(TC*(tubeI(floor(vP.x/SP))*9.+.02),1.);}`);
const darkMat=mat(`void main(){${PRE}vec3 c=vec3(.05)*(.5+ns(vP.xy*9.))*diffuseL(vP,N)+envL(vP,reflect(V,N),.15)*.04;gl_FragColor=vec4(c,1.);}`);

/* ---------- Geometrie ---------- */
function carGeo(nose){ // nose 1 vorn, -1 hinten, 0 keine
  const xs=[];if(nose){for(let i=0;i<=18;i++)xs.push(-24+i);for(let i=1;i<=70;i++){const s=i/70;xs.push(-6+6*(1-Math.pow(1-s,2.2)));}}else for(let i=0;i<=24;i++)xs.push(-24+i);
  const M=96,pos=[],idx=[];
  for(const x of xs){const u=nose?Math.min(1,Math.max(0,(x+6)/6)):0;
    const hw=1.5*Math.sqrt(Math.max(1e-5,1-Math.pow(u,2.6)));let top=3-2.35*Math.pow(u,1.9),bot=-.65+.3*Math.pow(u,3);
    let c=(top+bot)/2,hh=(top-bot)/2;hh*=Math.sqrt(Math.max(1e-5,1-Math.pow(u,14)));const n=5.2-2.4*u;
    for(let j=0;j<M;j++){const a=j/M*Math.PI*2,ca=Math.cos(a),sa=Math.sin(a);const z=hw*Math.sign(ca)*Math.pow(Math.abs(ca),2/n),y=c+hh*Math.sign(sa)*Math.pow(Math.abs(sa),2/n);
      pos.push(nose<0?-24-x:x,y,z);}}
  for(let i=0;i<xs.length-1;i++)for(let j=0;j<M;j++){const a=i*M+j,b=i*M+(j+1)%M,c=a+M,d=b+M;idx.push(a,b,c,b,d,c);}
  const g=new THREE.BufferGeometry();g.setAttribute('position',new THREE.Float32BufferAttribute(pos,3));g.setIndex(idx);g.computeVertexNormals();return g;}
const S=new THREE.Scene(),train=new THREE.Group(),statG=new THREE.Group(),tunG=new THREE.Group(),world=new THREE.Group();S.add(train,world);world.add(statG,tunG);
const box=(p,x,y,z,sx,sy,sz,m)=>{const b=new THREE.Mesh(new THREE.BoxGeometry(sx,sy,sz),m);b.position.set(x,y,z);p.add(b);return b;};
const NC=6,PIT=24.6;U.uLen.value=NC*PIT-.6;
const wheelG=new THREE.CylinderGeometry(.46,.46,.12,28).rotateX(Math.PI/2);
for(let i=0;i<NC;i++){const club=i%2===0,nose=i===0?1:i===NC-1?-1:0;
  const last=i===NC-1;
  const m=trainMat(club?texT:texM,nose,club?22.7:3.4,club?22.7:20.6);
  const g=new THREE.Group();g.position.x=-i*PIT;g.add(new THREE.Mesh(carGeo(nose),m));
  for(const bx of[-6.8,-19.5]){box(g,bx,-.62,0,3.4,.4,2.3,darkMat);for(const w of[-1.15,1.15])for(const z of[-.76,.76,1.12]){if(z>1){box(g,bx+w,-.72,1.18,.5,.36,.2,darkMat);continue;}const q=new THREE.Mesh(wheelG,darkMat);q.position.set(bx+w,-.72,z);g.add(q);}}
  if(!last)box(g,-24.3,1.1,0,.6,3.1,2.5,darkMat);
  g.traverse(o=>o.frustumCulled=true);train.add(g);}
const LEN=400;
const plane=(p,w,h,x,y,z,rx,ry,m)=>{const b=new THREE.Mesh(new THREE.PlaneGeometry(w,h),m);b.position.set(x,y,z);b.rotation.set(rx,ry,0);p.add(b);return b;};
plane(world,LEN,15.2,0,-1.3,4.5,-Math.PI/2,0,bedMat);
plane(world,LEN,15.2,0,4.6,4.5,Math.PI/2,0,wallMat);
plane(world,LEN,6,0,1.65,-3,0,0,wallMat);plane(world,LEN,6,0,1.65,12,0,Math.PI,wallMat);
for(const z of[-.72,.72])box(world,0,-1.22,z,LEN,.16,.075,railMat);
for(const z of[5.48,6.92])box(tunG,0,-1.22,z,LEN,.16,.075,railMat);
box(statG,0,-.65,6.9,LEN,1.3,10.3,platMat);
for(let x=-LEN/2;x<LEN/2;x+=8){
  for(const z of[2.7,8.2])box(world,x+4,4.25,z,3.2,.07,.12,tubeMat);
  for(const z of[2.7,8.2])box(world,x+4,4.36,z,3.4,.14,.26,darkMat);
  box(statG,x,2.3,5.4,.6,4.6,.6,wallMat);
  box(tunG,x,1.65,3.4,.45,6,.45,wallMat);
  box(world,x,4.45,4.5,.5,.4,15,wallMat);}

/* ---------- Post ---------- */
const fs=new THREE.Scene(),fcam=new THREE.OrthographicCamera(-1,1,1,-1,0,1),quad=new THREE.Mesh(new THREE.PlaneGeometry(2,2));quad.frustumCulled=false;fs.add(quad);
const rt=(w,h,o={})=>new THREE.WebGLRenderTarget(w,h,{type:THREE.HalfFloatType,minFilter:THREE.LinearFilter,magFilter:THREE.LinearFilter,depthBuffer:false,...o});
const main=rt(W,H,{depthBuffer:true});main.depthTexture=new THREE.DepthTexture(W,H,THREE.UnsignedIntType);
const mir=rt(W>>1,H>>1,{depthBuffer:true}),fog=rt(W>>2,H>>2),acc=rt(W,H,{type:THREE.FloatType});
const post=(f,u,o={})=>new THREE.ShaderMaterial({uniforms:{...U,...u},vertexShader:'varying vec2 v;void main(){v=uv;gl_Position=vec4(position.xy,0.,1.);}',fragmentShader:COMMON+'varying vec2 v;'+f,depthTest:false,depthWrite:false,...o});
const fogM=post(`uniform sampler2D tD;uniform mat4 iPV;uniform float uFog;
  float ins(vec3 ro,vec3 rd,vec3 l,float D){vec3 q=ro-l;float b=dot(q,rd),h=sqrt(max(dot(q,q)-b*b,.02));return(atan((D+b)/h)-atan(b/h))/h;}
  void main(){float d=texture2D(tD,v).r;vec4 p=iPV*vec4(v*2.-1.,d*2.-1.,1.);p/=p.w;vec3 rd=p.xyz-uCam;float D=min(length(rd),90.);rd=normalize(rd);vec3 c=vec3(0);
  float k0=floor(uCam.x/SP),dir=rd.x>0.?1.:-1.;
  for(int i=-1;i<9;i++){float k=k0+float(i)*dir;float I=tubeI(k);c+=TC*I*.0085*(ins(uCam,rd,vec3(k*SP+4.,4.1,2.7),D)+.7*ins(uCam,rd,vec3(k*SP+4.,4.1,8.2),D));}
  for(int j=-1;j<=1;j+=2){vec3 l=vec3(uTx-.3,.55,float(j)*.95);vec3 a=normalize(uCam-l);float ph=.12+2.2*pow(max(a.x,0.),3.);c+=vec3(1.,.97,.92)*uHead*.035*ph*ins(uCam,rd,l,D);
    vec3 t=vec3(uTx-uLen+.2,.55,float(j)*.95);vec3 e=normalize(uCam-t);c+=RED*uTail*.035*(.1+pow(max(-e.x,0.),2.))*ins(uCam,rd,t,D);}
  gl_FragColor=vec4(c*uFog,1.);}`,{tD:{value:main.depthTexture},iPV:{value:new THREE.Matrix4()},uFog:{value:1}});
const accM=post(`uniform sampler2D a,b;uniform float w;void main(){gl_FragColor=vec4((min(texture2D(a,v).rgb,vec3(30.))+texture2D(b,v).rgb)*w,1.);}`,{a:{value:main.texture},b:{value:fog.texture},w:{value:1/SUB}},{blending:THREE.CustomBlending,blendSrc:THREE.OneFactor,blendDst:THREE.OneFactor,transparent:true});
const NB=6,down=[],up=[];for(let i=0;i<NB;i++){down.push(rt(W>>(i+1),H>>(i+1)));up.push(rt(W>>(i+1),H>>(i+1)));}
const dM=post(`uniform sampler2D a;uniform vec2 px;void main(){vec3 s=vec3(0);for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++)s+=min(texture2D(a,v+vec2(x,y)*px).rgb,vec3(24.))*(x==0?2.:1.)*(y==0?2.:1.);gl_FragColor=vec4(s/16.,1.);}`,{a:{value:null},px:{value:new THREE.Vector2()}});
const uM=post(`uniform sampler2D a,b;uniform vec2 px;void main(){vec3 s=vec3(0);for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++)s+=texture2D(b,v+vec2(x,y)*px).rgb*(x==0?2.:1.)*(y==0?2.:1.);gl_FragColor=vec4(texture2D(a,v).rgb*.55+s/16.,1.);}`,{a:{value:null},b:{value:null},px:{value:new THREE.Vector2()}});
const outM=post(`uniform sampler2D a,b;uniform float uExp,uFade,uTitle,uFlash,uFr;uniform sampler2D tT;
  vec3 aces(vec3 x){return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.);}
  void main(){vec2 q=v-.5;float r2=dot(q,q);vec2 o=q*r2*.006;vec3 c=vec3(texture2D(a,v+o).r,texture2D(a,v).g,texture2D(a,v-o).b);
  c=mix(c,texture2D(b,v).rgb*.35,.13);
  c*=uExp*(1.-.9*r2);c*=uFade;c+=uFlash;
  if(uTitle>0.){vec3 t=texture2D(tT,v).rgb;c=t*uTitle;}
  c=aces(c);float l=dot(c,vec3(.3,.6,.1));c=mix(vec3(l),c,1.02);c=pow(c,vec3(1./2.2));c=mix(c,c*c*(3.-2.*c),.35);
  float n=h2(gl_FragCoord.xy*.73+fract(uFr*.618)*331.)+h2(gl_FragCoord.xy*.91+fract(uFr*.37)*177.)-1.;c+=n*.035*(1.-.5*l);
  gl_FragColor=vec4(c,1.);}`,{a:{value:acc.texture},b:{value:up[0].texture},uExp:{value:1},uFade:{value:1},uTitle:{value:0},uFlash:{value:0},uFr:{value:0},tT:{value:null}});
outM.uniforms.tT.value=canvas(W,H,(g,w,h)=>{g.fillStyle='#000';g.fillRect(0,0,w,h);g.fillStyle='#fff';g.textAlign='center';g.textBaseline='alphabetic';
  const f=(t,wd,y,wt,ls)=>{g.font=`${wt} 100px ${FONT}`;g.letterSpacing=ls*100+'px';const s=wd/(g.measureText(t).width-ls*100)*100;g.font=`${wt} ${s}px ${FONT}`;g.letterSpacing=ls*s+'px';g.fillText(t,w/2+ls*s/2,y);return s;};
  const wd=Math.min(w*.56,h*1.0);f('MIKKA',wd,h*.56,900,-.03);f('TRAIN TO THE CLUB',wd*.985,h*.56+wd*.115,700,.06);});
const pass=(m,t)=>{quad.material=m;R.setRenderTarget(t);R.render(fs,fcam);};

/* ---------- Regie ---------- */
const V3=(x,y,z)=>new THREE.Vector3(x,y,z),mix=(a,b,t)=>a+(b-a)*t,cl=t=>Math.min(1,Math.max(0,t)),ss=t=>{t=cl(t);return t*t*(3-2*t);};
const SPD=16/BEAT; // 2 Pfeiler pro Beat
const shake=(t,a)=>[Math.sin(t*31.7)*a+Math.sin(t*17.3)*a,Math.sin(t*37.1+1)*a+Math.sin(t*23.9)*a];
function direct(t){ // -> Zustand
  const b=t/BAR,beat=t/BEAT,k=Math.exp(-5*(beat%1));
  const s={mode:0,tx:0,pow:1,head:1,tail:1,door:0,on:1e4,cam:V3(0,1.5,5),look:V3(0,1.5,0),fov:45,exp:1,fade:1,title:0,flash:0,roll:0,strobe:0,fog:1,kick:k,party:1};
  s.strobe=((beat*2)%2>=1&&(beat*2)%1<.3)?1:0;
  const ride=(rx,ry,rz,lx,ly,lz,fov)=>{s.mode=1;s.tx=t*SPD;const q=shake(t,.006);s.cam=V3(s.tx+rx,ry+q[0],rz);s.look=V3(s.tx+lx,ly+q[0]*.5+q[1],lz);s.fov=fov;};
  if(b<2){const u=b/2; // Leerer Bahnsteig, Roehren zuenden, Lichter naehern sich
    s.on=-110+Math.floor(beat)*18+ (beat<1?-1e3:0);s.tx=mix(-175,-34,Math.pow(u,1.35));s.head=ss((u-.12)*3)*1.1;
    s.cam=V3(6-u*1.6,.75,3.55);s.look=V3(-20,1.05,1.2);s.fov=38;s.exp=1.15;s.party=.4;
  }else if(b<4){const u=(b-2)/2;s.tx=-34+(t-2*BAR)*35;const q=shake(t,.012*Math.exp(-Math.abs(s.tx-6)*.02)); // Durchfahrt
    s.cam=V3(5,1.35+q[0],5.6);const p=ss((u-.02)*3.2);s.look=V3(mix(-14,2.5,p),mix(1.1,1.35,p)+q[1],0);s.fov=mix(46,58,p);s.exp=1.1;
  }else if(b<6){const u=(b-4)/2;ride(-36.6+mix(-1.6,1.2,u),1.45,mix(10.6,9.2,u),-36.6+mix(-.8,.5,u),1.3,0,52);s.exp=1.35; // MIKKA
  }else if(b<8){const u=(b-6)/2;const p=ss(u*4.2);ride(mix(-36.6,-13.8,p)+mix(-1,1,u),1.35,mix(9.2,10.9,p)-u*.8,mix(-36,-13.8,p)+mix(-.8,.8,u),1.15,0,mix(52,56,p));s.exp=1.35; // TRAIN TO THE CLUB
  }else if(b<10){const u=(b-8)/2;ride(mix(15,8.2,ss(u)),mix(.55,1.0,u),mix(3.0,2.0,u),-1.5,mix(1.05,.85,u),mix(-.1,.0,u),mix(36,40,u));s.head=.5;s.fog=.3;s.exp=1.5; // Front
  }else if(b<12){const c=Math.floor(beat-40),f=beat%1; // Schnitte auf den Beat
    [()=>ride(-3.5+f*.4,-.95,1.95,-14,-.35,1.1,62),
     ()=>ride(-45.2+f*.3,1.75,4.2,-45.2,1.72,0,34),
     ()=>ride(-40.6+f*.5,1.3,3.1,-41.4+f*.5,1.35,0,50),
     ()=>ride(-28.0,2.35,3.0-f*.2,-28.0,2.4,0,30),
     ()=>ride(5.2-f*.5,.55,.9,0,.5,0,40),
     ()=>ride(-19+f*1.2,1.95,3.3,-17.5+f*1.2,1.85,0,46),
     ()=>ride(-9.4+f*.5,.9,4.2,-9.6+f*.5,.85,0,46),
     ()=>ride(-60+f*2,2.6,2.9,-20,1.2,1.0,50)][c]();
    s.exp=1.45;s.head=.5;s.fog=c===4?.22:.8;
  }else if(b<14){const u=(b-12)/2;const stop=64.6,p=cl(u/.5);s.tx=stop-46*Math.pow(1-p,2);if(u<.5){ // Einfahrt, Tueren auf
    const mx=stop-PIT-12;s.cam=V3(mx+mix(1.6,0,ss(u)),1.5,mix(9.7,8.9,u));s.look=V3(mx+mix(.8,0,ss(u)),1.35,0);s.fov=60;}
    else{const v=(u-.5)*2,dx=stop-PIT-20.6;s.cam=V3(dx+mix(1.9,1.1,v),1.25,mix(7.2,5.6,ss(v)));s.look=V3(dx+.1,1.2,1.4);s.fov=44;s.door=ss((v-.25)*3.2);}
    s.exp=1.3;s.party=1.2;
  }else if(b<15){const u=b-14;s.tx=u*u*30+10+U.uLen.value-2;s.tail=1.6; // Ausfahrt, rote Schlusslichter
    s.cam=V3(-1,1.05,2.9);s.look=V3(20,1.0,.6);s.fov=40;s.pow=mix(1,.0,ss((u-.35)*1.6));s.exp=1.2;s.fade=1-ss((u-.88)*8);
  }else{const u=b-15;const f=(beat%1);s.title=(u<.75?(.55+.75*k):(1.0))*(1-ss((u-.86)*7.5));if(beat%4<1&&f>.25&&f<.33)s.title*=.1;}
  return s;}
const cam=new THREE.PerspectiveCamera(45,W/H,.05,400);
// mehr Zwischenbilder, wo es schnell wird
const subs=t=>{const b=t/BAR;return Math.round(SUB*(b>=2&&b<4?4:b>=4&&b<8?2:b>=12&&b<12.7?3:b>=10&&b<12?1.7:1));};
window.frame=n=>{
  const t0=n/FPS,scale=subs(t0);const base=direct(t0+1e-4);
  R.setRenderTarget(acc);R.setClearColor(0,1);R.clear();
  if(!base.title)for(let i=0;i<scale;i++){
    const t=t0+1e-4+(i+.5)/scale*.5/FPS;const s=direct(t);
    const jx=((i*.7549+.5)%1)-.5,jy=((i*.5698+.5)%1)-.5;
    // Hochformat: Bildwinkel so weiten, dass die Schrift noch traegt
    cam.fov=W<H?Math.min(100,s.fov*1.35):s.fov;cam.position.copy(s.cam);cam.lookAt(s.look);cam.updateMatrixWorld();cam.updateProjectionMatrix();
    cam.projectionMatrix.elements[8]+=jx*2/W;cam.projectionMatrix.elements[9]+=jy*2/H;cam.projectionMatrixInverse.copy(cam.projectionMatrix).invert();
    U.uT.value=t;U.uKick.value=s.kick;U.uMode.value=s.mode;U.uTx.value=s.tx;U.uPow.value=s.pow;U.uHead.value=s.head;U.uTail.value=s.tail;U.uDoor.value=s.door;U.uParty.value=s.party;U.uOn.value=s.on;U.uStrobe.value=s.strobe;U.uCam.value.copy(s.cam);
    train.position.x=s.tx;world.position.x=Math.round(s.cam.x/16)*16;statG.visible=s.mode<.5;tunG.visible=!statG.visible;
    if(s.mode<.5){platMat.visible=false;U.uMir.value=1;R.setRenderTarget(mir);R.clear();R.render(S,cam);U.uMir.value=0;platMat.visible=true;}
    U.tMir.value=mir.texture;R.setRenderTarget(main);R.clear();R.render(S,cam);
    fogM.uniforms.iPV.value.multiplyMatrices(cam.projectionMatrix,cam.matrixWorldInverse).invert();fogM.uniforms.uFog.value=s.fog;pass(fogM,fog);
    accM.uniforms.w.value=1/scale;pass(accM,acc);}
  let src=acc.texture,sw=W,sh=H;for(let i=0;i<NB;i++){dM.uniforms.a.value=src;dM.uniforms.px.value.set(1/sw,1/sh);pass(dM,down[i]);src=down[i].texture;sw=down[i].width;sh=down[i].height;}
  let u=down[NB-1].texture;for(let i=NB-2;i>=0;i--){uM.uniforms.a.value=down[i].texture;uM.uniforms.b.value=u;uM.uniforms.px.value.set(1/down[i+1].width,1/down[i+1].height);pass(uM,up[i]);u=up[i].texture;}
  const o=outM.uniforms;o.uExp.value=base.exp*1.5;o.uFade.value=base.fade;o.uTitle.value=base.title;o.uFr.value=n;pass(outM,null);
  return cv.toDataURL('image/jpeg',.96);};
window.ready=true;
