package main

import (
	"syscall"
	"unsafe"
)

var (
	ole32                = syscall.NewLazyDLL("ole32.dll")
	procCoInitializeEx   = ole32.NewProc("CoInitializeEx")
	procCoCreateInstance = ole32.NewProc("CoCreateInstance")
	procCoTaskMemFree    = ole32.NewProc("CoTaskMemFree")
)

type GUID struct {
	Data1 uint32
	Data2 uint16
	Data3 uint16
	Data4 [8]byte
}

func mustGUID(s string) GUID {
	// format XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX
	var g GUID
	h := func(x string) uint64 {
		var v uint64
		for _, c := range x {
			v <<= 4
			switch {
			case c >= '0' && c <= '9':
				v |= uint64(c - '0')
			case c >= 'a' && c <= 'f':
				v |= uint64(c - 'a' + 10)
			case c >= 'A' && c <= 'F':
				v |= uint64(c - 'A' + 10)
			}
		}
		return v
	}
	g.Data1 = uint32(h(s[0:8]))
	g.Data2 = uint16(h(s[9:13]))
	g.Data3 = uint16(h(s[14:18]))
	g.Data4[0] = byte(h(s[19:21]))
	g.Data4[1] = byte(h(s[21:23]))
	for i := 0; i < 6; i++ {
		g.Data4[2+i] = byte(h(s[24+2*i : 26+2*i]))
	}
	return g
}

func coInit() {
	procCoInitializeEx.Call(0, 2) // COINIT_APARTMENTTHREADED
}

func coCreate(clsid, iid *GUID) uintptr {
	var p uintptr
	hr, _, _ := procCoCreateInstance.Call(uintptr(unsafe.Pointer(clsid)), 0, 1|4|16, uintptr(unsafe.Pointer(iid)), uintptr(unsafe.Pointer(&p)))
	if int32(hr) < 0 {
		logf("CoCreateInstance fehlgeschlagen: %08x", uint32(hr))
		return 0
	}
	return p
}

// vcall calls method idx of a COM object (stdcall, this first).
func vcall(obj uintptr, idx int, args ...uintptr) uintptr {
	if obj == 0 {
		return 0x80004003
	}
	vtbl := *(*uintptr)(unsafe.Pointer(obj))
	fn := *(*uintptr)(unsafe.Pointer(vtbl + uintptr(idx)*4))
	all := make([]uintptr, 0, len(args)+1)
	all = append(all, obj)
	all = append(all, args...)
	r, _, _ := syscall.SyscallN(fn, all...)
	return r
}

func release(obj uintptr) {
	if obj != 0 {
		vcall(obj, 2)
	}
}

func wstr(s string) *uint16 {
	p, _ := syscall.UTF16PtrFromString(s)
	return p
}

func fromW(p uintptr) string {
	if p == 0 {
		return ""
	}
	var u []uint16
	for i := 0; i < 4096; i++ {
		c := *(*uint16)(unsafe.Pointer(p + uintptr(i*2)))
		if c == 0 {
			break
		}
		u = append(u, c)
	}
	return syscall.UTF16ToString(u)
}

func coFree(p uintptr) {
	if p != 0 {
		procCoTaskMemFree.Call(p)
	}
}

func failed(hr uintptr) bool { return int32(hr) < 0 }
