// deskpet — the computer-side companion for the Desk Pet robot.
// One program for macOS, Windows and Linux:
//
//	deskpet install      set everything up (hooks, status line, background bridge, PATH)
//	deskpet uninstall    remove it again
//	deskpet status       is the robot connected? is everything set up?
//	deskpet test         make the robot show "thinking" for 3 seconds
//	deskpet usage        show the Claude usage screen on the robot
//	deskpet demo         show all Claude-mode looks
//	deskpet monitor on|off   system monitor mode (CPU, RAM, GPU, disk, network, battery)
//	deskpet log [n]      last n lines the robot reported
//	deskpet restart | stop | start   control the background bridge
//
// Internal (used by Claude Code and the service):
//
//	deskpet hook         Claude Code hook: reads the event JSON on stdin
//	deskpet statusline   Claude Code status line: prints a line, forwards plan usage
//	deskpet bridge       the background program that owns the robot's USB port
package main

import (
	"fmt"
	"net"
	"os"
	"path/filepath"
	"runtime"
	"strconv"
	"strings"
	"time"
)

const version = "1.3.1"

// The bridge listens here; hooks and commands send it one line per message.
const bridgeAddr = "127.0.0.1:47823"

func main() {
	consoleSetup()
	if isSetupLaunch() { // opened by double-click: friendly dialogs
		runSetup()
		return
	}
	if len(os.Args) < 2 {
		usage()
		return
	}
	cmd, args := os.Args[1], os.Args[2:]
	switch cmd {
	case "hook":
		src := ""
		if len(args) > 0 {
			src = args[0] // "codex" for Codex CLI hooks
		}
		runHook(src)
	case "statusline":
		runStatusline()
	case "bridge":
		runBridge()
	case "install":
		exitOn(runInstall())
	case "uninstall":
		exitOn(runUninstall())
	case "status":
		runStatus()
	case "test":
		if !robotConnected() {
			fmt.Println("The robot is not connected. Plug it in, then try again (deskpet status).")
			os.Exit(1)
		}
		send("@cc s=thinking id=deskpet-test")
		time.Sleep(3 * time.Second)
		send("@cc s=idle id=deskpet-test")
		fmt.Println("Sent. The robot should have looked up with an orange face.")
	case "usage":
		sendOrFail("usage", "The usage screen is on the robot for 8 seconds.")
	case "demo":
		sendOrFail("demo", "The robot shows all Claude-mode looks (about 30 seconds).")
	case "monitor": // system monitor mode on the robot
		switch strings.Join(args, " ") {
		case "on":
			sendOrFail("sys on", "Monitor mode on: the robot shows this computer's CPU, RAM, GPU and more.")
		case "off":
			sendOrFail("sys off", "Monitor mode off: back to the pet.")
		default:
			fmt.Println("usage: deskpet monitor on|off   (or press the robot's BOOT button 3 times)")
		}
	case "sysinfo": // print what the bridge sends for the monitor (troubleshooting)
		s := newSysSampler()
		time.Sleep(time.Second)
		fmt.Println(s.line())
	case "capture": // developer: save screenshots of every robot look into a folder
		dir, asGIF := "", false
		for _, a := range args {
			if a == "--gif" {
				asGIF = true
			} else {
				dir = a
			}
		}
		exitOn(runCapture(dir, asGIF))
	case "update-robot": // put the robot software inside this program onto the robot
		exitOn(runUpdateRobot(len(args) > 0 && args[0] == "--force"))
	case "send": // advanced: pass a raw line to the robot
		sendOrFail(strings.Join(args, " "), "Sent.")
	case "log":
		n := 30
		if len(args) > 0 {
			if v, err := strconv.Atoi(args[0]); err == nil {
				n = v
			}
		}
		printLog(n)
	case "restart":
		exitOn(serviceStop())
		exitOn(serviceStart())
		fmt.Println("Bridge restarted.")
	case "stop":
		exitOn(serviceStop())
		fmt.Println("Bridge stopped - the robot's USB port is free (deskpet start to resume).")
	case "start":
		exitOn(serviceStart())
		fmt.Println("Bridge started.")
	case "version", "--version", "-v":
		fmt.Printf("deskpet %s (%s/%s), robot software %d\n", version, runtime.GOOS, runtime.GOARCH, firmwareVersion())
	default:
		usage()
	}
}

func usage() {
	fmt.Print(`deskpet - companion app for the Desk Pet robot

  deskpet install      set everything up
  deskpet status       check the robot and the setup
  deskpet test         make the robot show "thinking" for 3 seconds
  deskpet usage        show the Claude usage screen on the robot
  deskpet demo         show all Claude-mode looks
  deskpet monitor on   show this computer's CPU / RAM / GPU on the robot (off: back to the pet)
  deskpet update-robot put the newest software on the robot (also done by install)
  deskpet log [n]      what the robot reported recently
  deskpet restart      restart the background bridge (also: stop, start)
  deskpet uninstall    remove Desk Pet from this computer
`)
}

func exitOn(err error) {
	if err != nil {
		fmt.Fprintln(os.Stderr, "deskpet:", err)
		os.Exit(1)
	}
}

// ---------- paths ----------

func homeDir() string {
	h, err := os.UserHomeDir()
	if err != nil {
		return "."
	}
	return h
}

// Claude Code's config folder (CLAUDE_CONFIG_DIR, or ~/.claude)
func claudeDir() string {
	if d := os.Getenv("CLAUDE_CONFIG_DIR"); d != "" {
		return d
	}
	return filepath.Join(homeDir(), ".claude")
}

func dataDir() string      { return filepath.Join(claudeDir(), "deskpet") }
func settingsPath() string { return filepath.Join(claudeDir(), "settings.json") }

func exeName() string {
	if runtime.GOOS == "windows" {
		return "deskpet.exe"
	}
	return "deskpet"
}
func binPath() string { return filepath.Join(dataDir(), "bin", exeName()) }

// ---------- talking to the bridge ----------

// send delivers one line to the bridge. Never blocks for long and never fails loudly:
// hooks must not slow Claude Code down when the robot is unplugged.
func send(line string) bool {
	c, err := net.DialTimeout("tcp", bridgeAddr, 300*time.Millisecond)
	if err != nil {
		return false
	}
	defer c.Close()
	_ = c.SetWriteDeadline(time.Now().Add(300 * time.Millisecond))
	_, err = c.Write([]byte(strings.ReplaceAll(line, "\n", " ") + "\n"))
	return err == nil
}

func sendOrFail(line, ok string) {
	if !robotConnected() {
		fmt.Println("The robot is not connected. Plug it in, then try again (deskpet status).")
		os.Exit(1)
	}
	if !send(line) {
		fmt.Println("The bridge is not running. Try: deskpet restart")
		os.Exit(1)
	}
	fmt.Println(ok)
}

func bridgeRunning() bool {
	c, err := net.DialTimeout("tcp", bridgeAddr, 300*time.Millisecond)
	if err != nil {
		return false
	}
	c.Close()
	return true
}

func robotPort() string {
	b, _ := os.ReadFile(filepath.Join(dataDir(), "robot"))
	return strings.TrimSpace(string(b))
}
func robotConnected() bool { return bridgeRunning() && robotPort() != "" }

// wire values: spaces and % are escaped so a value never splits the line
func enc(s string) string {
	s = strings.ReplaceAll(s, "%", "%25")
	return strings.ReplaceAll(s, " ", "%20")
}

// ---------- status / log ----------

func runStatus() {
	if bridgeRunning() {
		fmt.Println("Bridge:       running")
	} else {
		fmt.Println("Bridge:       NOT running  (try: deskpet restart)")
	}
	if p := robotPort(); p != "" && bridgeRunning() {
		fmt.Println("Robot:        connected (" + p + ")")
	} else {
		fmt.Println("Robot:        not found - plug it in with a USB-C data cable")
		if hint := portAccessHint(); hint != "" {
			fmt.Println("              " + hint)
		}
	}
	if b, err := os.ReadFile(settingsPath()); err == nil && strings.Contains(string(b), "deskpet") && strings.Contains(string(b), "\"hook\"") {
		fmt.Println("Claude hooks: installed")
	} else {
		fmt.Println("Claude hooks: missing (run: deskpet install)")
	}
	if codexHooksInstalled() {
		fmt.Println("Codex hooks:  installed")
	}
	if b, err := os.ReadFile(filepath.Join(dataDir(), "statusline.last")); err == nil {
		fmt.Println("Usage data:   last update " + strings.TrimSpace(string(b)))
	} else {
		fmt.Println("Usage data:   none yet - run 'claude' in a terminal once")
	}
}

func printLog(n int) {
	b, err := os.ReadFile(filepath.Join(dataDir(), "bridge.log"))
	if err != nil {
		fmt.Println("(no log yet)")
		return
	}
	lines := strings.Split(strings.TrimRight(string(b), "\n"), "\n")
	if len(lines) > n {
		lines = lines[len(lines)-n:]
	}
	fmt.Println(strings.Join(lines, "\n"))
}
