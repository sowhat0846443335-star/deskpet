//go:build darwin

package main

import (
	"os/exec"
	"regexp"
	"strconv"
)

var reIdle = regexp.MustCompile(`"HIDIdleTime" = (\d+)`)

// seconds since the last keyboard / mouse input; -1 when unknown
func idleSeconds() float64 {
	out, err := exec.Command("ioreg", "-c", "IOHIDSystem", "-d", "4").Output()
	if err != nil {
		return -1
	}
	m := reIdle.FindSubmatch(out)
	if m == nil {
		return -1
	}
	ns, err := strconv.ParseFloat(string(m[1]), 64)
	if err != nil {
		return -1
	}
	return ns / 1e9
}
