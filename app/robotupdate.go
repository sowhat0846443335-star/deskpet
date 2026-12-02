package main

// Updating the robot's firmware as part of install / update, or with `deskpet update-robot`.

import (
	"fmt"
	"os/exec"
	"runtime"
	"time"
)

var robotUpdateNote string // shown in the final setup dialog

// notify shows a non-blocking desktop notification where that is easy (no window on Windows)
func notify(msg string) {
	switch runtime.GOOS {
	case "darwin":
		_ = exec.Command("osascript", "-e", "display notification "+asQuoteAny(msg)+" with title \"Desk Pet\"").Start()
	case "linux":
		if p, err := exec.LookPath("notify-send"); err == nil {
			_ = exec.Command(p, "Desk Pet", msg).Start()
		}
	}
}

func asQuoteAny(s string) string {
	out := []byte{'"'}
	for _, c := range []byte(s) {
		if c == '"' || c == '\\' {
			out = append(out, '\\')
		}
		out = append(out, c)
	}
	return string(append(out, '"'))
}

// updateRobot flashes the robot when its firmware is older than the one inside this program
// (or always with force). The bridge must be stopped. Returns a short note for the user.
func updateRobot(force bool) string {
	want := firmwareVersion()
	port, have := findRobotPort()
	if port == "" {
		return ""
	}
	if !force && have >= want {
		return fmt.Sprintf("Robot software is up to date (version %d).", have)
	}
	fmt.Printf("Updating the robot (version %d -> %d). Keep it plugged in...\n", have, want)
	notify("Updating the robot - keep it plugged in (about 1 minute).")
	last := -1
	start := time.Now()
	err := flashRobot(port, func(pct int) {
		if pct/10 != last {
			last = pct / 10
			fmt.Printf("  %d%%\n", pct)
		}
	})
	if err != nil {
		return "The robot could not be updated: " + err.Error() + "\nUnplug it, plug it back in and run the setup again (Update)."
	}
	got := waitForRobot(20 * time.Second)
	fmt.Printf("Robot updated in %.0f s.\n", time.Since(start).Seconds())
	if got >= want {
		return fmt.Sprintf("✓ Robot updated to version %d.", got)
	}
	return "The robot was updated. If its screen stays dark, unplug it and plug it back in."
}

func runUpdateRobot(force bool) error {
	_ = serviceStop()
	time.Sleep(500 * time.Millisecond)
	note := updateRobot(force)
	if note == "" {
		note = "No robot found. Plug it in with a USB-C data cable and try again."
	}
	fmt.Println(note)
	return serviceStart()
}
