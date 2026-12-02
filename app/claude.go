package main

// Claude Code integration: the hook (session state) and the status line (plan usage).

import (
	"encoding/json"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strings"
	"time"
)

type hookInput struct {
	Event     string `json:"hook_event_name"`
	SessionID string `json:"session_id"`
	ToolName  string `json:"tool_name"`
	Message   string `json:"message"`
}

// runHook maps a Claude Code (or, with src "codex", a Codex CLI) hook event to a robot state
// and sends it. Always exits 0.
func runHook(src string) {
	if src == "codex" {
		defer fmt.Println("{}") // Codex wants JSON on stdout from some hooks (Stop); {} = carry on
	}
	raw, _ := io.ReadAll(io.LimitReader(os.Stdin, 8<<20))
	var in hookInput
	if json.Unmarshal(raw, &in) != nil {
		return
	}
	st, kind := "", ""
	switch in.Event {
	case "UserPromptSubmit":
		st = "thinking"
	case "PreToolUse":
		switch in.ToolName {
		case "AskUserQuestion", "ExitPlanMode":
			st, kind = "waiting", "q" // Claude is asking you something
		default:
			st = "working"
		}
	case "PostToolUse":
		st = "thinking"
	case "PermissionRequest": // Codex: about to ask for your approval
		st, kind = "waiting", "p"
	case "Notification":
		m := strings.ToLower(in.Message)
		switch {
		case strings.Contains(m, "permission") || strings.Contains(m, "approv"):
			st, kind = "waiting", "p" // needs your OK
		case strings.Contains(m, "waiting") || strings.Contains(m, "input"):
			st, kind = "waiting", "w" // finished, waiting for you to type
		}
	case "Stop":
		st = "done"
	case "SessionEnd":
		st = "idle"
	}
	if st == "" {
		return
	}
	id := in.SessionID
	if len(id) > 11 {
		id = id[:11]
	}
	if id == "" {
		id = "default"
	}
	tool := in.ToolName
	if len(tool) > 19 {
		tool = tool[:19]
	}
	line := fmt.Sprintf("@cc s=%s id=%s tool=%s kind=%s", st, enc(id), enc(tool), kind)
	if src != "" {
		line += " src=" + src
	}
	if !send(line) {
		wakeBridge()
	}
}

type rateWindow struct {
	UsedPercentage *float64 `json:"used_percentage"`
	ResetsAt       int64    `json:"resets_at"`
}
type statusInput struct {
	Model struct {
		DisplayName string `json:"display_name"`
	} `json:"model"`
	RateLimits struct {
		FiveHour *rateWindow `json:"five_hour"`
		SevenDay *rateWindow `json:"seven_day"`
	} `json:"rate_limits"`
}

// runStatusline prints "Model · Session x% · Week y%" and forwards the numbers to the robot.
func runStatusline() {
	raw, _ := io.ReadAll(io.LimitReader(os.Stdin, 8<<20))
	var in statusInput
	_ = json.Unmarshal(raw, &in)

	parts := []string{}
	if in.Model.DisplayName != "" {
		parts = append(parts, in.Model.DisplayName)
	}
	msg := "@usage"
	add := func(w *rateWindow, label, key, layout string) {
		if w == nil || w.UsedPercentage == nil {
			return
		}
		p := *w.UsedPercentage
		parts = append(parts, fmt.Sprintf("%s %.0f%%", label, p))
		when := ""
		if w.ResetsAt > 0 {
			when = time.Unix(w.ResetsAt, 0).Local().Format(layout)
		}
		msg += fmt.Sprintf(" s%s=%.1f r%s=%d t%s=%s", key, p, key, w.ResetsAt, key, enc(when))
	}
	add(in.RateLimits.FiveHour, "Session", "5", "3:04 PM")
	add(in.RateLimits.SevenDay, "Week", "7", "Mon 3:04 PM")
	fmt.Println(strings.Join(parts, " · "))

	_ = os.MkdirAll(dataDir(), 0o755)
	_ = os.WriteFile(filepath.Join(dataDir(), "statusline.last"), []byte(time.Now().Format("2006-01-02 15:04:05")+"\n"), 0o644)
	if msg != "@usage" {
		now := time.Now().Unix()
		if !send(fmt.Sprintf("%s at=%d now=%d", msg, now, now)) {
			wakeBridge()
		}
	}
}

// wakeBridge starts the background bridge when it is not running (for example after the
// computer restarted and the system did not start it). At most once a minute, never blocks for long.
func wakeBridge() {
	stamp := filepath.Join(dataDir(), "bridge.wake")
	if st, err := os.Stat(stamp); err == nil && time.Since(st.ModTime()) < time.Minute {
		return
	}
	_ = os.WriteFile(stamp, nil, 0o644)
	if _, err := os.Stat(binPath()); err != nil {
		return // not installed
	}
	_ = serviceStart()
}
