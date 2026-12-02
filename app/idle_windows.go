//go:build windows

package main

import (
	"syscall"
	"unsafe"
)

var (
	procGetLastInputInfo = syscall.NewLazyDLL("user32.dll").NewProc("GetLastInputInfo")
	procGetTickCount     = kernel32.NewProc("GetTickCount")
)

type lastInputInfo struct {
	cbSize uint32
	dwTime uint32
}

// seconds since the last keyboard / mouse input; -1 when unknown
func idleSeconds() float64 {
	li := lastInputInfo{cbSize: uint32(unsafe.Sizeof(lastInputInfo{}))}
	if r, _, _ := procGetLastInputInfo.Call(uintptr(unsafe.Pointer(&li))); r == 0 {
		return -1
	}
	now, _, _ := procGetTickCount.Call()
	return float64(uint32(now)-li.dwTime) / 1000
}
