//go:build linux

package main

import (
	"fmt"
	"os"
	"os/exec"
	"os/user"
	"strings"
)

// ask uses zenity (GNOME, most desktops) or kdialog (KDE), else asks in the terminal
func ask(msg string, buttons ...string) int {
	if z, err := exec.LookPath("zenity"); err == nil && os.Getenv("DISPLAY")+os.Getenv("WAYLAND_DISPLAY") != "" {
		if len(buttons) == 1 {
			_ = exec.Command(z, "--info", "--title", appTitle, "--no-wrap", "--text", msg).Run()
			return 0
		}
		args := []string{"--question", "--title", appTitle, "--no-wrap", "--text", msg,
			"--ok-label", buttons[0], "--cancel-label", buttons[len(buttons)-1]}
		if len(buttons) == 3 {
			args = append(args, "--extra-button", buttons[1])
		}
		out, err := exec.Command(z, args...).Output()
		if err == nil {
			return 0
		}
		if len(buttons) == 3 && strings.TrimSpace(string(out)) == buttons[1] {
			return 1
		}
		return len(buttons) - 1
	}
	if k, err := exec.LookPath("kdialog"); err == nil && os.Getenv("DISPLAY")+os.Getenv("WAYLAND_DISPLAY") != "" {
		if len(buttons) == 1 {
			_ = exec.Command(k, "--title", appTitle, "--msgbox", msg).Run()
			return 0
		}
		if len(buttons) == 2 {
			if exec.Command(k, "--title", appTitle, "--yes-label", buttons[0], "--no-label", buttons[1], "--yesno", msg).Run() == nil {
				return 0
			}
			return 1
		}
		err := exec.Command(k, "--title", appTitle, "--yes-label", buttons[0], "--no-label", buttons[1], "--cancel-label", buttons[2], "--yesnocancel", msg).Run()
		if err == nil {
			return 0
		}
		if e, ok := err.(*exec.ExitError); ok && e.ExitCode() == 1 {
			return 1
		}
		return 2
	}
	if len(buttons) == 1 {
		fmt.Println("\n" + msg + "\n")
		return 0
	}
	return textAsk(msg, buttons...)
}

func tell(msg string) { ask(msg, "OK") }

// fixPortAccess adds the user to the serial-port group with the system password prompt (pkexec)
func fixPortAccess() string {
	if portAccessHint() == "" {
		return ""
	}
	u, err := user.Current()
	if err != nil {
		return ""
	}
	group := ""
	for _, g := range []string{"dialout", "uucp"} {
		if _, err := user.LookupGroup(g); err == nil {
			group = g
			break
		}
	}
	if group == "" {
		return ""
	}
	if ask("Desk Pet needs permission to use USB ports.\nYour computer will ask for your password once.", "Allow", "Skip") != 0 {
		return portAccessHint()
	}
	var cmd *exec.Cmd
	if p, err := exec.LookPath("pkexec"); err == nil {
		cmd = exec.Command(p, "usermod", "-aG", group, u.Username)
	} else {
		cmd = exec.Command("sudo", "usermod", "-aG", group, u.Username)
		cmd.Stdin, cmd.Stdout, cmd.Stderr = os.Stdin, os.Stdout, os.Stderr
	}
	if cmd.Run() != nil {
		return portAccessHint()
	}
	return "USB permission added. Log out and log back in once (or restart the computer), then the robot will connect."
}
