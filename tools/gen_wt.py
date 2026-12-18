import math,sys
NF,NH=8,64
E=math.exp
def lata(h,p):
    q=[1,3,4,7,9,11,16,18,23,29,37,44]
    if h not in q: return .015*p,0
    i=q.index(h); return (i+1)**(-1.3+p*1.1)*(1+.6*math.sin(i*2.3+p*8)), i*i*p*1.3
def pliegue(h,p): return sum(math.sin((1+p*9)*math.sin(i/256*6.28318))*math.sin(i/256*6.28318*h) for i in range(256))/128,0
def voz(h,p):
    g=lambda c,w:E(-((h-c)**2)/w); return (g(1,1)*.8+g(3+p*9,3)+.6*g(9+p*16,8)+.04/h)/math.sqrt(h), h*p*.6
def goma(h,p):
    c=1+p*13; return E(-((h-c)**2)/(1.2+p*5))+(.9 if h==1 else 0)+.25*E(-((h-c*2.1)**2)/6), h*p*1.9
def org(h,p): return {1:1,2:.75*(1-p*.5),3:.55*p+.1,4:.4,6:.5*p,8:.35*p,10:.2*p,12:.2*p*p,16:.25*p*p}.get(h,0),0
T=[("NEON",lambda h,p:((1/h)*(1 if h%2 else 1-p*.9)*E(-h*(1-p)*.18),0)),("VOZ",voz),
("METAL",lambda h,p:((.15+abs(math.sin(h*(1+p*2.6))))*h**(-1.5+p*.75),h*h*p*.11)),("PLIEGUE",pliegue),("GOMA",goma),("LATA",lata),("ORGANO",org),
("SIERRA",lambda h,p:((1/h**(1.25-p*.45))*(.35+abs(math.cos(h*p*1.15))),h*p*.35))]
o=open(sys.argv[1],'w');o.write('#define WV_NT %d\nstatic const int8_t WV_SPEC[WV_NT][8][64][2] = {\n'%len(T))
for n,f in T:
    o.write('{')
    for k in range(NF):
        s=[f(h,k/(NF-1)) for h in range(1,NH+1)]; m=max(abs(a) for a,_ in s)
        # amplitud en raiz cuadrada con signo (mas rango en 8 bits), fase en 1/256 de vuelta
        o.write('{'+','.join('{%d,%d}'%(round(math.copysign(math.sqrt(abs(a)/m),a)*127),((round(p/6.28318*256)+128)%256)-128) for a,p in s)+'},\n')
    o.write('},\n')
o.write('};\nstatic const char *const N_WV_TAB[WV_NT]={'+','.join('"%s"'%n for n,_ in T)+'};\n')
o.close()
