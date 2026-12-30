"""muestrea.py PID SEGUNDOS SALIDA.json : pila del hilo principal cada ~3 ms"""
import ctypes as C, sys, time, json, collections
from ctypes import wintypes as W
k=C.WinDLL('kernel32',use_last_error=True); d=C.WinDLL('dbghelp',use_last_error=True); u=C.WinDLL('user32')
H=W.HANDLE; Q=C.c_uint64
pid,secs,out=int(sys.argv[1]),float(sys.argv[2]),sys.argv[3]
class TE(C.Structure): _fields_=[('s',W.DWORD),('u',W.DWORD),('tid',W.DWORD),('pid',W.DWORD),('b',W.LONG),('d',W.LONG),('f',W.DWORD)]
class ME(C.Structure): _fields_=[('s',W.DWORD),('id',W.DWORD),('pid',W.DWORD),('g',W.DWORD),('p',W.DWORD),('base',C.c_void_p),('size',W.DWORD),('h',W.HMODULE),('name',C.c_char*256),('path',C.c_char*260)]
class A(C.Structure): _fields_=[('Offset',Q),('Segment',W.WORD),('Mode',W.DWORD)]
class SF(C.Structure): _fields_=[('PC',A),('Ret',A),('Frame',A),('Stack',A),('BStore',A),('FT',C.c_void_p),('Params',Q*4),('Far',W.BOOL),('Virtual',W.BOOL),('Reserved',Q*3),('KdHelp',C.c_byte*256)]
k.OpenProcess.restype=k.OpenThread.restype=k.CreateToolhelp32Snapshot.restype=H
k.CreateToolhelp32Snapshot.argtypes=[W.DWORD,W.DWORD]
for f in ('Module32First','Module32Next','Thread32First','Thread32Next'): getattr(k,f).argtypes=[H,C.c_void_p]
for f in ('SuspendThread','ResumeThread'): getattr(k,f).argtypes=[H]
k.GetThreadContext.argtypes=[H,C.c_void_p]
p=k.OpenProcess(0x1fffff,False,pid)
snap=k.CreateToolhelp32Snapshot(0x18,pid); m=ME(); m.s=C.sizeof(m); mods=[]
ok=k.Module32First(snap,C.byref(m))
while ok: mods.append((m.base,m.size,m.path.decode('mbcs'))); ok=k.Module32Next(snap,C.byref(m))
# hilo de la ventana principal
tids=collections.Counter()
P=C.WINFUNCTYPE(W.BOOL,W.HWND,W.LPARAM)
def cb(h,l):
    q=W.DWORD(); t=u.GetWindowThreadProcessId(h,C.byref(q))
    if q.value==pid: tids[t]+=1
    return True
u.EnumWindows(P(cb),0); tid=tids.most_common(1)[0][0]
th=k.OpenThread(0x1fffff,False,tid)
d.SymInitialize.argtypes=[H,C.c_char_p,W.BOOL]; d.SymSetOptions(0x4); d.SymInitialize(p,None,True)
d.SymFunctionTableAccess64.argtypes=[H,Q]; d.SymFunctionTableAccess64.restype=C.c_void_p
d.SymGetModuleBase64.argtypes=[H,Q]; d.SymGetModuleBase64.restype=Q
d.StackWalk64.argtypes=[W.DWORD,H,H,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p]
fa=C.cast(d.SymFunctionTableAccess64,C.c_void_p); gb=C.cast(d.SymGetModuleBase64,C.c_void_p)
buf=(C.c_byte*(1232+16))(); ctx=(C.addressof(buf)+15)&~15
res=[]; fin=time.time()+secs
while time.time()<fin:
    C.memset(ctx,0,1232); C.c_uint32.from_address(ctx+0x30).value=0x10000b
    if k.SuspendThread(th)==0xffffffff: break
    st=[]
    if k.GetThreadContext(th,ctx):
        s=SF(); s.PC.Offset=Q.from_address(ctx+0xf8).value; s.Frame.Offset=Q.from_address(ctx+0xa0).value; s.Stack.Offset=Q.from_address(ctx+0x98).value
        s.PC.Mode=s.Frame.Mode=s.Stack.Mode=3
        for _ in range(70):
            if not d.StackWalk64(0x8664,p,th,C.byref(s),ctx,None,fa,gb,None) or not s.PC.Offset: break
            st.append(s.PC.Offset)
    k.ResumeThread(th); res.append(st); time.sleep(.002)
json.dump({'mods':mods,'pilas':res},open(out,'w')); print(len(res),'muestras; profundidad media',sum(map(len,res))/max(1,len(res)))
