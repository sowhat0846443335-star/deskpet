package main

// Installer: copies the program, merges Claude Code settings, sets up the background
// bridge and puts `deskpet` on the PATH. Safe to run again (it updates in place).

import (
	"encoding/json"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"time"
)

var hookEvents = []string{"UserPromptSubmit", "PreToolUse", "PostToolUse", "Notification", "Stop", "SessionEnd"}

func runInstall() error {
	fmt.Println("Installing Desk Pet...")
	if err := os.MkdirAll(filepath.Dir(binPath()), 0o755); err != nil {
		return err
	}
	_ = serviceStop() // an older bridge may hold the binary / the port

	// 1) the program itself
	if err := copySelf(binPath()); err != nil {
		return fmt.Errorf("copy program: %w", err)
	}
	cleanupOldScripts()

	// 1b) the robot's own software, when this program carries a newer one (bridge is stopped now)
	robotUpdateNote = updateRobot(false)
	if robotUpdateNote != "" {
		fmt.Println(robotUpdateNote)
	}

	// 2) Claude Code hooks + status line (keeps everything else in settings.json)
	note, err := mergeSettings(true)
	if err != nil {
		return fmt.Errorf("update %s: %w", settingsPath(), err)
	}
	if note != "" {
		fmt.Println(note)
	}

	// 2b) Codex CLI hooks, when Codex is installed
	if note, err := mergeCodexHooks(true); err != nil {
		fmt.Println("Codex:", err)
	} else if note != "" {
		fmt.Println(note)
	}

	// 3) background bridge that starts with the computer
	if err := serviceInstall(); err != nil {
		return fmt.Errorf("background bridge: %w", err)
	}

	// 4) `deskpet` on the PATH for new terminals
	if msg := addToPath(); msg != "" {
		fmt.Println(msg)
	}

	time.Sleep(4 * time.Second)
	fmt.Println()
	runStatus()
	fmt.Println()
	fmt.Println("Done. Plug the robot in with a USB-C data cable; Claude Code will show up on it.")
	fmt.Println("Start a new Claude Code session so it picks up the new settings.")
	if hint := portAccessHint(); hint != "" {
		fmt.Println(hint)
	}
	return nil
}

func runUninstall() error {
	_ = serviceStop()
	_ = serviceRemove()
	if _, err := os.Stat(settingsPath()); err == nil {
		if _, err := mergeSettings(false); err != nil {
			return err
		}
	}
	_, _ = mergeCodexHooks(false)
	removeFromPath()
	if err := os.RemoveAll(dataDir()); err != nil && runtime.GOOS != "windows" {
		return err
	}
	if runtime.GOOS == "windows" { // a running exe cannot delete itself: finish after exit
		_ = os.RemoveAll(filepath.Join(dataDir(), "bridge.log"))
	}
	fmt.Println("Desk Pet removed from this computer.")
	return nil
}

func copySelf(dst string) error {
	src, err := os.Executable()
	if err != nil {
		return err
	}
	if s, _ := filepath.EvalSymlinks(src); s != "" {
		src = s
	}
	if d, _ := filepath.Abs(dst); d == src {
		return nil // already running from the installed copy
	}
	in, err := os.Open(src)
	if err != nil {
		return err
	}
	defer in.Close()
	tmp := dst + ".new"
	out, err := os.OpenFile(tmp, os.O_CREATE|os.O_TRUNC|os.O_WRONLY, 0o755)
	if err != nil {
		return err
	}
	if _, err := io.Copy(out, in); err != nil {
		out.Close()
		return err
	}
	out.Close()
	if runtime.GOOS == "windows" {
		_ = os.Rename(dst, dst+".old") // Windows cannot overwrite an exe that might be in use
		_ = os.Remove(dst + ".old")
	}
	return os.Rename(tmp, dst)
}

// files from the earlier macOS shell-script version
func cleanupOldScripts() {
	for _, f := range []string{"deskpet-bridge", "deskpet-hook.sh", "deskpet-statusline.sh", "lib.sh", "install.sh", "deskpet", "bridge.fifo", "config", "host", "usage.last", "bridge.err"} {
		_ = os.Remove(filepath.Join(dataDir(), f))
	}
}

// isOurs reports whether a hook entry / status line belongs to Desk Pet (old scripts or this program)
func isOurs(v any) bool {
	b, _ := json.Marshal(v)
	s := strings.ReplaceAll(string(b), `\\`, "/")
	return strings.Contains(s, ".claude/deskpet") || strings.Contains(s, "deskpet/bin/")
}

// a command Claude Code can run on every platform (forward slashes work in bash and PowerShell)
func cmdPath() string {
	p := filepath.ToSlash(binPath())
	if strings.ContainsAny(p, " ") {
		return `"` + p + `"`
	}
	return p
}

// mergeSettings adds (install=true) or removes our hooks and status line, leaving the rest alone.
func mergeSettings(install bool) (string, error) {
	cfg := map[string]any{}
	path := settingsPath()
	if b, err := os.ReadFile(path); err == nil && len(strings.TrimSpace(string(b))) > 0 {
		if err := json.Unmarshal(b, &cfg); err != nil {
			return "", fmt.Errorf("settings.json is not valid JSON, fix it first: %w", err)
		}
		_ = os.WriteFile(path+".before-deskpet", b, 0o600) // backup
	}
	hooks, _ := cfg["hooks"].(map[string]any)
	if hooks == nil {
		hooks = map[string]any{}
	}
	for _, ev := range hookEvents {
		list, _ := hooks[ev].([]any)
		kept := []any{}
		for _, e := range list {
			if !isOurs(e) {
				kept = append(kept, e)
			}
		}
		if install {
			h := map[string]any{"type": "command", "command": filepath.ToSlash(binPath()), "args": []any{"hook"}, "timeout": 5}
			entry := map[string]any{"hooks": []any{h}}
			if ev == "PreToolUse" || ev == "PostToolUse" {
				entry["matcher"] = "*"
			}
			kept = append(kept, entry)
		}
		if len(kept) > 0 {
			hooks[ev] = kept
		} else {
			delete(hooks, ev)
		}
	}
	if len(hooks) > 0 {
		cfg["hooks"] = hooks
	} else {
		delete(cfg, "hooks")
	}
	note := ""
	sl, hasSL := cfg["statusLine"]
	if install {
		if !hasSL || isOurs(sl) {
			cfg["statusLine"] = map[string]any{"type": "command", "command": cmdPath() + " statusline", "refreshInterval": 60}
		} else {
			note = "NOTE: you already have your own statusLine, so it was left as is. The robot will not show usage numbers."
		}
	} else if hasSL && isOurs(sl) {
		delete(cfg, "statusLine")
	}
	out, err := json.MarshalIndent(cfg, "", "  ")
	if err != nil {
		return "", err
	}
	if err := os.MkdirAll(filepath.Dir(path), 0o755); err != nil {
		return "", err
	}
	tmp := path + ".tmp"
	if err := os.WriteFile(tmp, append(out, '\n'), 0o600); err != nil {
		return "", err
	}
	return note, os.Rename(tmp, path)
}
