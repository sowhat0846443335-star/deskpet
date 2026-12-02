package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestMergeSettings(t *testing.T) {
	dir := t.TempDir()
	t.Setenv("CLAUDE_CONFIG_DIR", dir)
	in := `{ "theme": "dark", "hooks": { "PostToolUse": [ { "matcher": "Write", "hooks": [ { "type": "command", "command": "prettier --write" } ] },
	  { "matcher": "*", "hooks": [ { "type": "command", "command": "~/.claude/deskpet/deskpet-hook.sh", "timeout": 5 } ] } ] },
	  "statusLine": { "type": "command", "command": "~/.claude/deskpet/deskpet-statusline.sh" } }`
	p := filepath.Join(dir, "settings.json")
	os.WriteFile(p, []byte(in), 0o600)

	if _, err := mergeSettings(true); err != nil {
		t.Fatal(err)
	}
	b, _ := os.ReadFile(p)
	var cfg map[string]any
	if err := json.Unmarshal(b, &cfg); err != nil {
		t.Fatal("not valid JSON:", err)
	}
	if cfg["theme"] != "dark" {
		t.Error("lost an unrelated setting")
	}
	hooks := cfg["hooks"].(map[string]any)
	for _, ev := range hookEvents {
		if _, ok := hooks[ev]; !ok {
			t.Errorf("missing %s", ev)
		}
	}
	post := hooks["PostToolUse"].([]any)
	if len(post) != 2 || !strings.Contains(string(b), "prettier --write") {
		t.Errorf("PostToolUse should keep prettier + 1 deskpet entry, got %d", len(post))
	}
	if strings.Contains(string(b), "deskpet-hook.sh") || strings.Contains(string(b), "deskpet-statusline.sh") {
		t.Error("old shell-script entries were not replaced")
	}
	if !strings.Contains(string(b), `"hook"`) || !strings.Contains(string(b), "statusline") {
		t.Error("new hook / statusline not written")
	}
	if _, err := os.Stat(p + ".before-deskpet"); err != nil {
		t.Error("no backup")
	}
	// running it twice must not duplicate entries
	mergeSettings(true)
	b2, _ := os.ReadFile(p)
	if strings.Count(string(b2), `"hook"`) != len(hookEvents) {
		t.Errorf("duplicated entries after a second install: %d", strings.Count(string(b2), `"hook"`))
	}
	// uninstall leaves only the user's own things
	mergeSettings(false)
	b3, _ := os.ReadFile(p)
	if strings.Contains(string(b3), "deskpet") || !strings.Contains(string(b3), "prettier") || strings.Contains(string(b3), "statusLine") {
		t.Errorf("uninstall result wrong:\n%s", b3)
	}
}

func TestOwnStatusLineKept(t *testing.T) {
	dir := t.TempDir()
	t.Setenv("CLAUDE_CONFIG_DIR", dir)
	os.WriteFile(filepath.Join(dir, "settings.json"), []byte(`{"statusLine":{"type":"command","command":"my-line.sh"}}`), 0o600)
	note, _ := mergeSettings(true)
	b, _ := os.ReadFile(filepath.Join(dir, "settings.json"))
	if !strings.Contains(string(b), "my-line.sh") || note == "" {
		t.Error("a user's own status line must be kept, with a note")
	}
}
