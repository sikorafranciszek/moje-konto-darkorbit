// Draws space on the graphics card: stars, a nebula and, when asked, a planet with a satellite. space(canvas, planet) gives {start, stop, picture}.
function space(canvas,planet){
const g=canvas.getContext('webgl',{antialias:false,alpha:false,preserveDrawingBuffer:true,powerPreference:'low-power'});if(!g)return{start(){},stop(){},picture:()=>''};
const vs='attribute vec2 p;void main(){gl_Position=vec4(p,0.,1.);}',fs=`precision highp float;uniform vec2 r;uniform float t,planet;
float h(vec2 p){p=fract(p*vec2(123.34,456.21));p+=dot(p,p+45.32);return fract(p.x*p.y);}
float n(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+vec2(1,1)),f.x),f.y);}
float fbm(vec2 p){float a=.5,s=0.;for(int i=0;i<6;i++){s+=a*n(p);p=mat2(1.6,1.2,-1.2,1.6)*p+7.3;a*=.5;}return s;}
vec3 stars(vec2 u,float k,float d){vec2 q=u*k,i=floor(q),f=fract(q)-.5;float a=h(i+k);if(a<d)return vec3(0);vec2 o=(vec2(h(i+3.1),h(i+7.7))-.5)*.7;float l=length(f-o),b=(a-d)/(1.-d);float s=(1.-smoothstep(0.,.09*b+.02,l))*(.55+.45*sin(t*(.5+2.*h(i+9.))+40.*a));return s*mix(vec3(.65,.85,1.),vec3(1.,.82,.6),step(.72,h(i+5.)))*(.35+b);}
void main(){vec2 u=(gl_FragCoord.xy-.5*r)/r.y,w=u+vec2(t*.0016,0.);
 float a=fbm(w*1.5+2.),b=fbm(w*2.3+a*1.7+9.),c=fbm(w*4.+b*1.6-3.);
 vec3 o=vec3(.010,.017,.030);
 o+=vec3(.035,.13,.21)*pow(b,2.)*smoothstep(.32,.95,a)*1.5;o+=vec3(.46,.17,.035)*pow(c,3.1)*smoothstep(.45,.88,b)*1.5;o+=vec3(.06,.20,.29)*pow(c,5.)*2.*smoothstep(.35,.8,a);
 o*=1.-.55*smoothstep(.45,.7,fbm(w*3.1+20.));
 o+=stars(w,26.,.93)*.8+stars(w+4.,58.,.93)*.55+stars(w+9.,110.,.95)*.35;
 if(planet>.5){vec2 q=u-vec2(.30*r.x/r.y*.98,-.06);float R=.40,d=length(q);vec3 L=normalize(vec3(-.72,.62,.30));
  o+=vec3(.95,.45,.14)*.30*exp(-3.6*length(u-vec2(.30*r.x/r.y-.31,.23)));
  float glow=exp(-16.*max(d-R,0.));vec2 dir=q/max(d,.001);o+=vec3(.16,.52,.92)*glow*(.10+.62*max(dot(dir,normalize(L.xy)),0.));
  if(d<R){float z=sqrt(R*R-d*d);vec3 N=vec3(q,z)/R;vec2 m=vec2(atan(N.x,N.z)+t*.012,asin(clamp(N.y,-1.,1.)));
   float e=fbm(m*3.2+3.),f=fbm(m*8.+e*2.4),v=fbm(vec2(m.x*1.6,m.y*9.)+e*1.8);float l=max(dot(N,L),0.),lit=smoothstep(0.,.55,l);
   vec3 s=mix(vec3(.045,.075,.105),vec3(.30,.245,.19),v);s=mix(s,vec3(.62,.40,.20),smoothstep(.55,.85,f)*.75);s*=.55+.9*f;
   vec3 p=s*lit*2.1;float rim=pow(1.-N.z,3.);p+=vec3(.20,.60,.95)*rim*(lit*1.5+.05);
   vec2 k2=mat2(.8,.6,-.6,.8)*m;float city=smoothstep(.62,1.,n(k2*150.))*smoothstep(.42,.85,n(k2*43.+5.))*1.5*smoothstep(.50,.74,e)*(1.-smoothstep(0.,.14,l))*smoothstep(.05,.4,N.z);p+=vec3(1.,.58,.22)*city;
   o=mix(p,o,smoothstep(R-.0035,R,d));}
  float th=-.38;mat2 ro=mat2(cos(th),-sin(th),sin(th),cos(th));vec2 k=ro*q;float e1=length(k/vec2(.60,.165));float ring=(1.-smoothstep(0.,.0052,abs(e1-1.)*.32));
  bool front=k.y<0.;if(front||d>R){float an=atan(k.y/.165,k.x/.60),run=mod(an-t*.16,6.2832);float tail=exp(-(6.2832-run)*.55);o+=vec3(.38,.85,1.)*ring*(.20+1.2*tail);}
  vec2 sp=vec2(cos(t*.16)*.60,sin(t*.16)*.165);if(sp.y<0.||length(sp*ro)>R){float s=length(k-sp);o+=vec3(.85,.97,1.)*((1.-smoothstep(.003,.0085,s))+.0009/(s*s+.0010)*.5);}
 }
 vec2 v=gl_FragCoord.xy/r;o*=.72+.55*pow(16.*v.x*v.y*(1.-v.x)*(1.-v.y),.32);
 o=o/(1.+.35*o);o=pow(max(o,0.),vec3(.86));o+=(h(gl_FragCoord.xy+t)-.5)/200.;gl_FragColor=vec4(o,1.);}`;
const mk=(k,s)=>{const x=g.createShader(k);g.shaderSource(x,s);g.compileShader(x);return x},P=g.createProgram();g.attachShader(P,mk(g.VERTEX_SHADER,vs));g.attachShader(P,mk(g.FRAGMENT_SHADER,fs));g.linkProgram(P);if(!g.getProgramParameter(P,g.LINK_STATUS))return{start(){},stop(){},picture:()=>''};
g.useProgram(P);g.bindBuffer(g.ARRAY_BUFFER,g.createBuffer());g.bufferData(g.ARRAY_BUFFER,new Float32Array([-1,-1,3,-1,-1,3]),g.STATIC_DRAW);const l=g.getAttribLocation(P,'p');g.enableVertexAttribArray(l);g.vertexAttribPointer(l,2,g.FLOAT,false,0,0);
const U=k=>g.getUniformLocation(P,k),ur=U('r'),ut=U('t'),up=U('planet');let on=false,last=0;const calm=matchMedia('(prefers-reduced-motion:reduce)').matches;
function draw(t,w,h){if(canvas.width!==w||canvas.height!==h){canvas.width=w;canvas.height=h}g.viewport(0,0,w,h);g.uniform2f(ur,w,h);g.uniform1f(ut,t);g.uniform1f(up,planet?1:0);g.drawArrays(g.TRIANGLES,0,3)}
function step(now){if(!on)return;requestAnimationFrame(step);if(now-last<32||document.hidden)return;last=now;const w=Math.round(canvas.clientWidth),h=Math.round(canvas.clientHeight);if(w&&h)draw(calm?40:40+now/1000,w,h)}
return{start(){if(!on){on=true;requestAnimationFrame(step)}},stop(){on=false},picture(w,h){draw(55,w,h);return canvas.toDataURL('image/jpeg',.88)}}}
