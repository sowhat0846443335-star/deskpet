//go:build linux

package main

// Linux: a systemd user service keeps the bridge running (XDG autostart when there is no systemd).

import (
	"fmt"
	"os"
	"os/exec"
	"os/user"
	"path/filepath"
	"strconv"
	"strings"
	"syscall"
)

func consoleSetup() {}

func unitPath() string {
	cfg := os.Getenv("XDG_CONFIG_HOME")
	if cfg == "" {
		cfg = filepath.Join(homeDir(), ".config")
	}
	return filepath.Join(cfg, "systemd", "user", "deskpet.service")
}
func autostartPath() string {
	return filepath.Join(homeDir(), ".config", "autostart", "deskpet.desktop")
}

func haveSystemd() bool {
	return exec.Command("systemctl", "--user", "show-environment").Run() == nil
}

func serviceInstall() error {
	if haveSystemd() {
		unit := fmt.Sprintf("[Unit]\nDescription=Desk Pet USB bridge\n\n[Service]\nExecStart=%s bridge\nRestart=always\nRestartSec=3\n\n[Install]\nWantedBy=default.target\n", binPath())
		if err := os.MkdirAll(filepath.Dir(unitPath()), 0o755); err != nil {
			return err
		}
		if err := os.WriteFile(unitPath(), []byte(unit), 0o644); err != nil {
			return err
		}
		_ = exec.Command("systemctl", "--user", "daemon-reload").Run()
		if out, err := exec.Command("systemctl", "--user", "enable", "--now", "deskpet.service").CombinedOutput(); err != nil {
			return fmt.Errorf("systemctl: %s", strings.TrimSpace(string(out)))
		}
		return nil
	}
	desktop := fmt.Sprintf("[Desktop Entry]\nType=Application\nName=Desk Pet bridge\nExec=%s bridge\nX-GNOME-Autostart-enabled=true\nNoDisplay=true\n", binPath())
	_ = os.MkdirAll(filepath.Dir(autostartPath()), 0o755)
	if err := os.WriteFile(autostartPath(), []byte(desktop), 0o644); err != nil {
		return err
	}
	return serviceStart()
}

func serviceStart() error {
	if haveSystemd() {
		if _, err := os.Stat(unitPath()); err == nil {
			return exec.Command("systemctl", "--user", "restart", "deskpet.service").Run()
		}
	}
	cmd := exec.Command(binPath(), "bridge")
	cmd.SysProcAttr = &syscall.SysProcAttr{Setsid: true}
	return cmd.Start()
}

func serviceStop() error {
	if haveSystemd() {
		_ = exec.Command("systemctl", "--user", "stop", "deskpet.service").Run()
	}
	if b, err := os.ReadFile(filepath.Join(dataDir(), "bridge.pid")); err == nil {
		if pid, err := strconv.Atoi(strings.TrimSpace(string(b))); err == nil {
			if p, err := os.FindProcess(pid); err == nil {
				_ = p.Signal(syscall.SIGTERM)
			}
		}
	}
	_ = os.WriteFile(filepath.Join(dataDir(), "robot"), nil, 0o644)
	return nil
}

func serviceRemove() error {
	if haveSystemd() {
		_ = exec.Command("systemctl", "--user", "disable", "deskpet.service").Run()
	}
	_ = os.Remove(unitPath())
	_ = os.Remove(autostartPath())
	return nil
}

func addToPath() string { return linkIntoLocalBin() }
func removeFromPath()   { _ = os.Remove(filepath.Join(homeDir(), ".local", "bin", "deskpet")) }

// USB serial ports on Linux belong to the dialout (Debian/Ubuntu) or uucp (Arch) group
func portAccessHint() string {
	u, err := user.Current()
	if err != nil {
		return ""
	}
	gids, _ := u.GroupIds()
	for _, name := range []string{"dialout", "uucp"} {
		g, err := user.LookupGroup(name)
		if err != nil {
			continue
		}
		for _, id := range gids {
			if id == g.Gid {
				return ""
			}
		}
		return fmt.Sprintf("To let Desk Pet use USB ports, run once:  sudo usermod -aG %s %s   then log out and back in.", name, u.Username)
	}
	return ""
}
