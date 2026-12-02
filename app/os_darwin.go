//go:build darwin

package main

// macOS: a LaunchAgent keeps the bridge running; ~/.local/bin/deskpet goes on the PATH.

import (
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
)

const agentLabel = "com.deskpet.bridge"

func consoleSetup() {}

func plistPath() string {
	return filepath.Join(homeDir(), "Library", "LaunchAgents", agentLabel+".plist")
}
func guiDomain() string { return fmt.Sprintf("gui/%d", os.Getuid()) }

func serviceInstall() error {
	plist := fmt.Sprintf(`<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>Label</key><string>%s</string>
  <key>ProgramArguments</key><array><string>%s</string><string>bridge</string></array>
  <key>RunAtLoad</key><true/>
  <key>KeepAlive</key><true/>
</dict></plist>
`, agentLabel, binPath())
	if err := os.MkdirAll(filepath.Dir(plistPath()), 0o755); err != nil {
		return err
	}
	if err := os.WriteFile(plistPath(), []byte(plist), 0o644); err != nil {
		return err
	}
	return serviceStart()
}

func serviceStart() error {
	_ = exec.Command("launchctl", "bootout", guiDomain()+"/"+agentLabel).Run()
	if out, err := exec.Command("launchctl", "bootstrap", guiDomain(), plistPath()).CombinedOutput(); err != nil {
		return fmt.Errorf("launchctl: %s", strings.TrimSpace(string(out)))
	}
	return nil
}

func serviceStop() error {
	_ = exec.Command("launchctl", "bootout", guiDomain()+"/"+agentLabel).Run()
	_ = exec.Command("pkill", "-f", "deskpet-bridge").Run() // old shell-script bridge
	_ = os.WriteFile(filepath.Join(dataDir(), "robot"), nil, 0o644)
	return nil
}

func serviceRemove() error { return os.Remove(plistPath()) }

func addToPath() string      { return linkIntoLocalBin() }
func removeFromPath()        { _ = os.Remove(filepath.Join(homeDir(), ".local", "bin", "deskpet")) }
func portAccessHint() string { return "" }
