//go:build darwin

package main

import (
	"os/exec"
	"strings"
)

func asQuote(s string) string {
	return `"` + strings.ReplaceAll(strings.ReplaceAll(s, `\`, `\\`), `"`, `\"`) + `"`
}

// ask shows a dialog; buttons[0] is the main choice. Returns the index pressed (last = closed).
func ask(msg string, buttons ...string) int {
	q := make([]string, len(buttons))
	for i, b := range buttons { // macOS puts the main button on the right
		q[len(buttons)-1-i] = asQuote(b)
	}
	script := "display dialog " + asQuote(msg) + " with title " + asQuote(appTitle) +
		" buttons {" + strings.Join(q, ",") + "} default button " + asQuote(buttons[0]) + " with icon note"
	out, err := exec.Command("osascript", "-e", script).Output()
	if err != nil {
		return len(buttons) - 1
	}
	got := strings.TrimSpace(strings.TrimPrefix(strings.TrimSpace(string(out)), "button returned:"))
	for i, b := range buttons {
		if b == got {
			return i
		}
	}
	return len(buttons) - 1
}

func tell(msg string) { ask(msg, "OK") }

func fixPortAccess() string { return "" }
