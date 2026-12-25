import re, sys, pathlib
root = pathlib.Path(sys.argv[1]) / "src"
def edit(name, fn):
    p = root / name; old = p.read_text(); new = fn(old)
    assert new != old, f"{name}: nothing changed"
    p.write_text(new); print("patched", name)
def one(a, b):
    def f(s):
        assert s.count(a) == 1, (a, s.count(a)); return s.replace(a, b)
    return f
CALL = "\tMOVQ\t_cgo_ps5_syscall(SB), R11\n\tCALL\tR11"
def syscalls(s): return re.sub(r"^\tSYSCALL[ \t]*$", CALL, s, flags=re.M)
for f in ("runtime/sys_freebsd_amd64.s", "syscall/asm_unix_amd64.s", "syscall/asm9_unix2_amd64.s"):
    edit(f, syscalls); assert not re.search(r"^\tSYSCALL", (root/f).read_text(), re.M)
edit("runtime/cgo.go", lambda s: one("//go:linkname _cgo_getstackbound _cgo_getstackbound\n",
     "//go:linkname _cgo_getstackbound _cgo_getstackbound\n//go:linkname _cgo_ps5_syscall _cgo_ps5_syscall\n")(
     one("\t_cgo_getstackbound            unsafe.Pointer\n", "\t_cgo_getstackbound            unsafe.Pointer\n\t_cgo_ps5_syscall              unsafe.Pointer\n")(s)))
edit("runtime/cgo/freebsd.go", lambda s: s + """
//go:cgo_import_static x_ps5_syscall
//go:linkname x_ps5_syscall x_ps5_syscall
//go:linkname _cgo_ps5_syscall _cgo_ps5_syscall
var x_ps5_syscall byte
var _cgo_ps5_syscall = &x_ps5_syscall
""")
def stat(s):
    s = one("r1, r2, err = call(ps5SysFstatat, a1, a2, uintptr(unsafe.Pointer(&st)), a4, 0, 0)", "err = ps5StatPath(call, a1, a2, &st, a4)\n\t\tif err != 0 {\n\t\t\tr1 = ^uintptr(0)\n\t\t}")(s)
    s = one("_, _, e := rawSysDirect6(ps5SysFstatat, a1, a2, uintptr(unsafe.Pointer(st)), a4&ps5AtNofollow, 0, 0)\n\t\t\treturn e", "return ps5StatPath(rawSysDirect6, a1, a2, st, a4&ps5AtNofollow)")(s)
    return s + """
func ps5StatPath(call ps5Call, dir, path uintptr, st *ps5Stat, flags uintptr) (err Errno) {
	to := uintptr(unsafe.Pointer(st))
	if int32(dir) == ps5AtFdcwd || *(*byte)(unsafe.Pointer(path)) == '/' {
		if flags&ps5AtNofollow != 0 {
			if _, _, err = call(ps5SysLstat, path, to, 0, 0, 0, 0); err != EPERM && err != ENOSYS {
				return err
			}
		}
		_, _, err = call(ps5SysStat, path, to, 0, 0, 0, 0)
		return err
	}
	if _, _, err = call(ps5SysFstatat, dir, path, to, flags, 0, 0); err != EPERM && err != ENOSYS {
		return err
	}
	fd, _, err := call(SYS_OPENAT, dir, path, O_RDONLY|O_NONBLOCK|O_CLOEXEC, 0, 0, 0)
	if err != 0 {
		return err
	}
	_, _, err = call(ps5SysFstat, fd, to, 0, 0, 0, 0)
	call(SYS_CLOSE, fd, 0, 0, 0, 0, 0)
	return err
}
"""
edit("syscall/ps5_freebsd_amd64.go", stat)
name = "ps5_folder_freebsd_amd64.go"
(root / "syscall" / name).write_text((pathlib.Path(__file__).parent / name).read_text())
def paths(s):
    parts = re.split(r"(?m)^(?=func )", s); done = []
    for i, p in enumerate(parts):
        who = re.match(r"func (\w+)", p); who = who and who.group(1)
        if who in ("Fstatat", "utimensat"):
            fd = "fd" if who == "Fstatat" else "dirfd"
            parts[i] = p.replace("\tvar _p0 *byte\n", f"\tif {fd} == _AT_FDCWD {{\n\t\tpath = ps5FullPath(path)\n\t}}\n\tvar _p0 *byte\n", 1)
        elif who == "Chdir":
            parts[i] = "func Chdir(path string) (err error) { return ps5Chdir(path) }\n\n"
        elif who == "Symlink":
            parts[i] = p.replace("BytePtrFromString(link)", "ps5PathPtr(link)")
        elif who not in ("mknodat", "Setlogin"):
            parts[i] = p.replace("BytePtrFromString(", "ps5PathPtr(")
        if parts[i] != p: done.append(who)
    print("  paths:", *done)
    assert {"Open", "Mkdir", "Unlink", "Rmdir", "Rename", "Truncate", "Fstatat", "utimensat", "Chdir", "Access"} <= set(done)
    return "".join(parts)
edit("syscall/zsyscall_freebsd_amd64.go", paths)
edit("syscall/syscall_bsd.go", one("func Getwd() (string, error) {\n", "func Getwd() (string, error) {\n\tif runtime.GOOS == \"freebsd\" {\n\t\treturn ps5Getwd()\n\t}\n"))
edit("os/removeall_at.go", one("func removeAll(path string) error {\n", "var removeAllByPath func(string) error\n\nfunc removeAll(path string) error {\n\tif removeAllByPath != nil {\n\t\treturn removeAllByPath(path)\n\t}\n"))
noat = (root / "os/removeall_noat.go").read_text()
noat = one("//go:build (js && wasm) || plan9\n", "")(one("func removeAll(path string) error {", "func init() { removeAllByPath = removeAllNoAt }\n\nfunc removeAllNoAt(path string) error {")(noat))
(root / "os/removeall_ps5_freebsd.go").write_text(noat)
def threads(s):
    s = one("#else\n\tpthread_attr_getstacksize(&attr, &size);\n#endif", "#else\n\tsize = 1 << 20;\n\tpthread_attr_setstacksize(&attr, size);\n#endif")(s)
    s = one("\tpthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);\n\terr = _cgo_try_pthread_create(&p, &attr, func, NULL);",
            "\tpthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);\n\tpthread_attr_setstacksize(&attr, 1 << 20);\n\terr = _cgo_try_pthread_create(&p, &attr, func, NULL);")(s)
    return one("#elif defined(__illumos__)", "#elif defined(__illumos__) || defined(__PROSPERO__) || defined(__ORBIS__)")(s)
edit("runtime/cgo/pthread_unix.c", threads)
def memory(s):
    s = one('#include "libcgo.h"\n', '#include "libcgo.h"\n\n#if defined(__PROSPERO__) || defined(__ORBIS__)\nuintptr_t ps5_go_mmap(void *, uintptr_t, int, int, int, uint32_t);\nint ps5_go_munmap(void *, uintptr_t);\n#define munmap ps5_go_munmap\n#endif\n')(s)
    return one("\tvoid *p;\n\n", "\tvoid *p;\n\n#if defined(__PROSPERO__) || defined(__ORBIS__)\n\treturn ps5_go_mmap(addr, length, prot, flags, fd, offset);\n#endif\n")(s)
edit("runtime/cgo/gcc_mmap.c", memory)
edit("runtime/cgo/pthread_unix.c", one("#include <pthread.h>\n#include <string.h>\n", "#include <pthread.h>\n#if defined(__PROSPERO__) || defined(__ORBIS__)\n#include <pthread_np.h>\n#endif\n#include <string.h>\n"))
