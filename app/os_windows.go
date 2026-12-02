//go:build windows

package main

// Windows: the program is built as a windowless app (-H windowsgui) so the bridge never opens a
// console window. When run from a terminal it attaches to that console for its output; when run
// by Claude Code it uses the pipes it is given. The bridge starts at sign-in from the Run key.

import (
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"syscall"
)

var (
	kernel32          = syscall.NewLazyDLL("kernel32.dll")
	procAttachConsole = kernel32.NewProc("AttachConsole")
)

const attachParentProcess = ^uint32(0) // (DWORD)-1

func consoleSetup() {
	// already have usable handles (pipes from Claude Code)? keep them
	if _, err := os.Stdout.Stat(); err == nil {
		return
	}
	if r, _, _ := procAttachConsole.Call(uintptr(attachParentProcess)); r == 0 {
		return
	}
	if f, err := os.OpenFile("CONOUT$", os.O_WRONLY, 0); err == nil {
		os.Stdout, os.Stderr = f, f
	}
	if f, err := os.OpenFile("CONIN$", os.O_RDONLY, 0); err == nil {
		os.Stdin = f
	}
}

const runKey = `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`

func hidden(cmd *exec.Cmd) *exec.Cmd {
	cmd.SysProcAttr = &syscall.SysProcAttr{HideWindow: true, CreationFlags: 0x08000000} // CREATE_NO_WINDOW
	return cmd
}

func serviceInstall() error {
	val := `"` + binPath() + `" bridge`
	if err := hidden(exec.Command("reg", "add", runKey, "/v", "DeskPet", "/t", "REG_SZ", "/d", val, "/f")).Run(); err != nil {
		return err
	}
	return serviceStart()
}

func serviceStart() error {
	if bridgeRunning() {
		return nil
	}
	cmd := exec.Command(binPath(), "bridge")
	cmd.SysProcAttr = &syscall.SysProcAttr{HideWindow: true, CreationFlags: 0x00000008 | 0x00000200} // DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP
	return cmd.Start()
}

func serviceStop() error {
	if b, err := os.ReadFile(filepath.Join(dataDir(), "bridge.pid")); err == nil {
		if pid, err := strconv.Atoi(strings.TrimSpace(string(b))); err == nil && pid != os.Getpid() {
			if p, err := os.FindProcess(pid); err == nil {
				_ = p.Kill()
			}
		}
	}
	_ = os.WriteFile(filepath.Join(dataDir(), "robot"), nil, 0o644)
	return nil
}

func serviceRemove() error {
	return hidden(exec.Command("reg", "delete", runKey, "/v", "DeskPet", "/f")).Run()
}

// adds the program folder to the user's PATH (new terminals)
func addToPath() string {
	dir := filepath.Dir(binPath())
	script := `$d='` + dir + `'; $p=[Environment]::GetEnvironmentVariable('Path','User'); if (-not $p) {$p=''}; ` +
		`if (($p -split ';') -notcontains $d) { [Environment]::SetEnvironmentVariable('Path', ($p.TrimEnd(';') + ';' + $d).TrimStart(';'), 'User'); 'added' }`
	out, err := hidden(exec.Command("powershell", "-NoProfile", "-Command", script)).Output()
	if err == nil && strings.Contains(string(out), "added") {
		return "Open a new terminal to use the 'deskpet' command."
	}
	return ""
}

func removeFromPath() {
	dir := filepath.Dir(binPath())
	script := `$d='` + dir + `'; $p=[Environment]::GetEnvironmentVariable('Path','User'); if ($p) { [Environment]::SetEnvironmentVariable('Path', (($p -split ';') | Where-Object { $_ -ne $d }) -join ';', 'User') }`
	_ = hidden(exec.Command("powershell", "-NoProfile", "-Command", script)).Run()
}

func portAccessHint() string { return "" }

// quiet runs helper commands without flashing a console window
func quiet(c *exec.Cmd) *exec.Cmd { return hidden(c) }
