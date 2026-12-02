//go:build linux

package main

import (
	"os/exec"
	"strconv"
	"strings"
)

// seconds since the last keyboard / mouse input; needs xprintidle (X11). -1 when unknown (e.g. Wayland)
func idleSeconds() float64 {
	p, err := exec.LookPath("xprintidle")
	if err != nil {
		return -1
	}
	out, err := exec.Command(p).Output()
	if err != nil {
		return -1
	}
	ms, err := strconv.ParseFloat(strings.TrimSpace(string(out)), 64)
	if err != nil {
		return -1
	}
	return ms / 1000
}
