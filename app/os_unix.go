//go:build darwin || linux

package main

import (
	"os"
	"os/exec"
	"path/filepath"
	"strings"
)

// linkIntoLocalBin puts ~/.local/bin/deskpet on the PATH (zsh and bash), returns a note for the user
func linkIntoLocalBin() string {
	bin := filepath.Join(homeDir(), ".local", "bin")
	_ = os.MkdirAll(bin, 0o755)
	link := filepath.Join(bin, "deskpet")
	_ = os.Remove(link)
	if err := os.Symlink(binPath(), link); err != nil {
		return ""
	}
	// note: don't trust this process's PATH (the installer may be started from a shell that
	// already has ~/.local/bin); look at the shell start-up files the user's terminal reads
	line := "\n# added by Desk Pet installer\nexport PATH=\"$HOME/.local/bin:$PATH\"\n"
	added := false
	for _, rc := range []string{".zshrc", ".bashrc"} {
		p := filepath.Join(homeDir(), rc)
		b, err := os.ReadFile(p)
		if err != nil && rc == ".bashrc" {
			continue // only touch .bashrc when it exists
		}
		if strings.Contains(string(b), ".local/bin") {
			continue
		}
		f, err := os.OpenFile(p, os.O_CREATE|os.O_APPEND|os.O_WRONLY, 0o644)
		if err == nil {
			_, _ = f.WriteString(line)
			f.Close()
			added = true
		}
	}
	if added {
		return "Open a new terminal to use the 'deskpet' command."
	}
	return ""
}

// quiet runs helper commands as-is on macOS / Linux (Windows hides their window)
func quiet(c *exec.Cmd) *exec.Cmd { return c }
