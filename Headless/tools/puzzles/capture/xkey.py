import ctypes, sys, time

disp_name, key, hold = sys.argv[1].encode(), sys.argv[2].encode(), float(sys.argv[3]) if len(sys.argv) > 3 else 1.0
x11 = ctypes.CDLL('libX11.so.6')
xtst = ctypes.CDLL('libXtst.so.6')
x11.XOpenDisplay.restype = ctypes.c_void_p
x11.XOpenDisplay.argtypes = [ctypes.c_char_p]
x11.XStringToKeysym.restype = ctypes.c_ulong
x11.XStringToKeysym.argtypes = [ctypes.c_char_p]
x11.XKeysymToKeycode.restype = ctypes.c_ubyte
x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
x11.XFlush.argtypes = [ctypes.c_void_p]
x11.XCloseDisplay.argtypes = [ctypes.c_void_p]
xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
d = x11.XOpenDisplay(disp_name)
if not d:
    sys.exit('cannot open display')
code = x11.XKeysymToKeycode(d, x11.XStringToKeysym(key))
xtst.XTestFakeKeyEvent(d, code, 1, 0)
x11.XFlush(d)
time.sleep(hold)
xtst.XTestFakeKeyEvent(d, code, 0, 0)
x11.XFlush(d)
x11.XCloseDisplay(d)
print('key', key.decode(), 'code', code)
