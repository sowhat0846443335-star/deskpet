package main

// Double-click setup: when the downloaded program is opened with no arguments (from Finder,
// Explorer or a file manager) it shows simple dialogs instead of a command list:
//   not installed  -> "Install Desk Pet?"  -> installs, then says whether the robot is found
//   installed      -> Update / Uninstall / Close
// The installed copy (the `deskpet` command) still prints the command list.

import (
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"time"
)

const appTitle = "Desk Pet"

// isSetupLaunch: no arguments and not running from the installed copy
func isSetupLaunch() bool {
	if len(os.Args) > 1 && !strings.HasPrefix(os.Args[1], "-psn") { // -psn: old macOS Finder launch
		return false
	}
	self, err := os.Executable()
	if err != nil {
		return false
	}
	if s, _ := filepath.EvalSymlinks(self); s != "" {
		self = s
	}
	inst, _ := filepath.EvalSymlinks(binPath())
	return inst == "" || inst != self
}

func runSetup() {
	installed := false
	if _, err := os.Stat(binPath()); err == nil {
		installed = true
	}
	if !installed {
		if ask("Install Desk Pet on this computer?\n\nThe robot will show what Claude Code is doing and this computer's CPU, RAM and GPU. Nothing else is changed.", "Install", "Cancel") != 0 {
			return
		}
	} else {
		switch ask("Desk Pet is already installed.", "Update", "Uninstall", "Close") {
		case 0: // update = install again
		case 1:
			if ask("Remove Desk Pet from this computer?", "Uninstall", "Cancel") != 0 {
				return
			}
			if err := runUninstall(); err != nil {
				tell("Could not remove Desk Pet:\n\n" + err.Error())
				return
			}
			tell("Desk Pet was removed. You can unplug the robot.")
			return
		default:
			return
		}
	}
	if err := runInstall(); err != nil {
		tell("Installation failed:\n\n" + err.Error() + "\n\nPlease send this message to support.")
		return
	}
	tell(afterInstallMessage())
}

func afterInstallMessage() string {
	// give the bridge a moment to find a robot that is already plugged in
	for i := 0; i < 6 && !robotConnected(); i++ {
		time.Sleep(time.Second)
	}
	msg := "Desk Pet is installed and starts by itself with the computer.\n\n"
	if robotUpdateNote != "" && robotUpdateNote[0] != 'R' { // "Robot software is up to date" needs no mention
		msg += robotUpdateNote + "\n\n"
	}
	if robotConnected() {
		msg += "✓ Robot found. It is ready.\n\n"
	} else {
		msg += "Now plug the robot in with its USB-C cable (a data cable, not charge-only).\n\n"
	}
	msg += "• Tap the robot's head twice: show CPU / RAM / GPU, tap twice again: back to the pet.\n" +
		"• Tap the head 4 times: menu with games, a focus timer and settings.\n" +
		"• Using Claude Code? Open a new Claude Code session; the robot follows along."
	if note := fixPortAccess(); note != "" {
		msg += "\n\n" + note
	} else if hint := portAccessHint(); hint != "" {
		msg += "\n\n" + hint
	}
	return msg
}

// textAsk is the fallback when there is no dialog tool (e.g. Linux without zenity): ask in the terminal
func textAsk(msg string, buttons ...string) int {
	fmt.Println("\n" + msg + "\n")
	for i, b := range buttons {
		fmt.Printf("  %d) %s\n", i+1, b)
	}
	fmt.Print("\nChoose [1]: ")
	var in string
	_, _ = fmt.Scanln(&in)
	if in == "" {
		return 0
	}
	var n int
	if _, err := fmt.Sscanf(in, "%d", &n); err == nil && n >= 1 && n <= len(buttons) {
		return n - 1
	}
	return len(buttons) - 1
}
