//go:build windows

package main

import (
	"syscall"
	"unsafe"
)

var procMessageBox = syscall.NewLazyDLL("user32.dll").NewProc("MessageBoxW")

const (
	mbOK              = 0x0
	mbOKCancel        = 0x1
	mbYesNoCancel     = 0x3
	mbIconInfo        = 0x40
	mbIconQ           = 0x20
	mbTopmost         = 0x40000
	idOK, idYes, idNo = 1, 6, 7
)

func msgBox(text string, flags uintptr) int {
	t, _ := syscall.UTF16PtrFromString(text)
	c, _ := syscall.UTF16PtrFromString(appTitle)
	r, _, _ := procMessageBox.Call(0, uintptr(unsafe.Pointer(t)), uintptr(unsafe.Pointer(c)), flags|mbTopmost)
	return int(r)
}

// ask: Windows message boxes have fixed buttons, so the choices are named in the text.
func ask(msg string, buttons ...string) int {
	switch len(buttons) {
	case 1:
		msgBox(msg, mbOK|mbIconInfo)
		return 0
	case 2:
		if msgBox(msg+"\n\nOK = "+buttons[0], mbOKCancel|mbIconQ) == idOK {
			return 0
		}
		return 1
	default:
		switch msgBox(msg+"\n\nYes = "+buttons[0]+"\nNo = "+buttons[1]+"\nCancel = "+buttons[2], mbYesNoCancel|mbIconQ) {
		case idYes:
			return 0
		case idNo:
			return 1
		}
		return 2
	}
}

func tell(msg string) { msgBox(msg, mbOK|mbIconInfo) }

func fixPortAccess() string { return "" }
