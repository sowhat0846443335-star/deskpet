package main

// Codex CLI integration: lifecycle hooks in ~/.codex/hooks.json (or $CODEX_HOME/hooks.json)
// run `deskpet hook codex`, so the robot follows Codex the same way it follows Claude Code.
// Codex asks you to review and trust new hooks once, the first time it starts after install.

import (
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"strings"
)

var codexEvents = []string{"UserPromptSubmit", "PreToolUse", "PostToolUse", "PermissionRequest", "Stop", "SessionEnd"}

func codexDir() string {
	if d := os.Getenv("CODEX_HOME"); d != "" {
		return d
	}
	return filepath.Join(homeDir(), ".codex")
}

// mergeCodexHooks adds (install=true) or removes our hooks. Does nothing when Codex is not installed.
// Returns a note for the user, or "".
func mergeCodexHooks(install bool) (string, error) {
	dir := codexDir()
	if st, err := os.Stat(dir); err != nil || !st.IsDir() {
		return "", nil // no Codex on this computer
	}
	path := filepath.Join(dir, "hooks.json")
	cfg := map[string]any{}
	if b, err := os.ReadFile(path); err == nil && len(strings.TrimSpace(string(b))) > 0 {
		if err := json.Unmarshal(b, &cfg); err != nil {
			return "", fmt.Errorf("%s is not valid JSON, fix it first: %w", path, err)
		}
		_ = os.WriteFile(path+".before-deskpet", b, 0o600)
	} else if !install {
		return "", nil
	}
	hooks, _ := cfg["hooks"].(map[string]any)
	if hooks == nil {
		hooks = map[string]any{}
	}
	for _, ev := range codexEvents {
		list, _ := hooks[ev].([]any)
		kept := []any{}
		for _, e := range list {
			if !isOurs(e) {
				kept = append(kept, e)
			}
		}
		if install {
			h := map[string]any{"type": "command", "command": cmdPath() + " hook codex", "timeout": 5}
			kept = append(kept, map[string]any{"hooks": []any{h}})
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
	if len(cfg) == 0 && !install {
		return "", os.Remove(path)
	}
	out, err := json.MarshalIndent(cfg, "", "  ")
	if err != nil {
		return "", err
	}
	tmp := path + ".tmp"
	if err := os.WriteFile(tmp, append(out, '\n'), 0o600); err != nil {
		return "", err
	}
	if err := os.Rename(tmp, path); err != nil {
		return "", err
	}
	if install {
		return "Codex found: the robot follows Codex too. Codex asks you once to trust the new Desk Pet hooks.", nil
	}
	return "", nil
}

func codexHooksInstalled() bool {
	b, err := os.ReadFile(filepath.Join(codexDir(), "hooks.json"))
	return err == nil && strings.Contains(string(b), "hook codex")
}
