package main

// The bridge: the only program that opens the robot's USB port.
// It listens on 127.0.0.1 for one-line messages from hooks and commands and forwards them,
// finds the robot again after it is unplugged, and re-sends the last usage numbers on connect.

import (
	"bufio"
	"fmt"
	"net"
	"os"
	"path/filepath"
	"regexp"
	"runtime"
	"strconv"
	"strings"
	"sync"
	"time"

	"go.bug.st/serial"
	"go.bug.st/serial/enumerator"
)

var (
	logMu      sync.Mutex
	usageMu    sync.Mutex
	lastUsage  string    // last @usage line without at=/now= (dedupe)
	lastSentAt time.Time // when that was last forwarded
	reAtNow    = regexp.MustCompile(` (at|now)=\d+`)
)

func logf(format string, a ...any) {
	logMu.Lock()
	defer logMu.Unlock()
	p := filepath.Join(dataDir(), "bridge.log")
	if st, err := os.Stat(p); err == nil && st.Size() > 256<<10 { // keep the log small
		if b, err := os.ReadFile(p); err == nil {
			_ = os.WriteFile(p, b[len(b)/2:], 0o644)
		}
	}
	f, err := os.OpenFile(p, os.O_CREATE|os.O_APPEND|os.O_WRONLY, 0o644)
	if err != nil {
		return
	}
	defer f.Close()
	fmt.Fprintf(f, "%s %s\n", time.Now().Format("15:04:05"), fmt.Sprintf(format, a...))
}

func setRobot(port string) {
	_ = os.WriteFile(filepath.Join(dataDir(), "robot"), []byte(port+"\n"), 0o644)
}

func runBridge() {
	_ = os.MkdirAll(dataDir(), 0o755)
	ln, err := net.Listen("tcp", bridgeAddr)
	if err != nil {
		return // another bridge is already running
	}
	_ = os.WriteFile(filepath.Join(dataDir(), "bridge.pid"), []byte(strconv.Itoa(os.Getpid())), 0o644)
	setRobot("")
	logf("bridge %s started (%s)", version, runtime.GOOS)

	msgs := make(chan string, 200)
	go func() {
		for {
			c, err := ln.Accept()
			if err != nil {
				continue
			}
			go func(c net.Conn) {
				defer c.Close()
				_ = c.SetReadDeadline(time.Now().Add(2 * time.Second))
				sc := bufio.NewScanner(c)
				for sc.Scan() {
					if line := strings.TrimSpace(sc.Text()); line != "" {
						select {
						case msgs <- line:
						default: // queue full: drop
						}
					}
				}
			}(c)
		}
	}()

	for {
		port, name := findRobot()
		if port == nil {
			setRobot("")
			drain(msgs) // stale while unplugged (usage is cached by drain)
			time.Sleep(3 * time.Second)
			continue
		}
		logf("robot connected on %s", name)
		setRobot(name)
		serve(port, msgs)
		port.Close()
		setRobot("")
		logf("robot disconnected")
	}
}

// drain throws away queued messages, keeping usage numbers in the cache
func drain(msgs chan string) {
	for {
		select {
		case m := <-msgs:
			if strings.HasPrefix(m, "@usage") {
				cacheUsage(m)
			}
		default:
			return
		}
	}
}

func cacheUsage(m string) {
	_ = os.WriteFile(filepath.Join(dataDir(), "usage.msg"), []byte(reAtNow.ReplaceAllString(m, "")+atOf(m)), 0o644)
}

// atOf keeps the " at=<measured>" part of a usage line
func atOf(m string) string {
	if i := strings.Index(m, " at="); i >= 0 {
		j := strings.IndexByte(m[i+1:], ' ')
		if j < 0 {
			return m[i:]
		}
		return m[i : i+1+j]
	}
	return fmt.Sprintf(" at=%d", time.Now().Unix())
}

// serve forwards messages until the port fails
func serve(port serial.Port, msgs chan string) {
	dead := make(chan struct{})
	go func() { // read the robot's output so it never blocks, and log what matters
		defer close(dead)
		// read the port directly (a timeout returns 0 bytes, which bufio would treat as an error)
		var line []byte
		buf := make([]byte, 256)
		idle := 0
		for {
			n, err := port.Read(buf)
			if err != nil {
				return
			}
			if n == 0 { // read timeout: make sure the device still exists
				idle++
				if idle%10 == 0 && !portStillThere(port) {
					return
				}
				continue
			}
			idle = 0
			for _, ch := range buf[:n] {
				if ch == '\n' {
					s := strings.TrimSpace(string(line))
					line = line[:0]
					for _, k := range []string{"cc_show=", "usage ", "event=", "sing=", "sys="} {
						if strings.HasPrefix(s, k) {
							logf("robot: %s", s)
							break
						}
					}
				} else if len(line) < 512 {
					line = append(line, ch)
				}
			}
		}
	}()

	write := func(s string) bool {
		_, err := port.Write([]byte(s + "\n"))
		return err == nil
	}
	// the robot forgets usage when it restarts: give it the last numbers
	if b, err := os.ReadFile(filepath.Join(dataDir(), "usage.msg")); err == nil && len(b) > 0 {
		if write(fmt.Sprintf("%s now=%d", strings.TrimSpace(string(b)), time.Now().Unix())) {
			logf("re-sent last usage numbers")
		}
	}
	sys := newSysSampler()
	tick := time.NewTicker(2 * time.Second)
	defer tick.Stop()
	for {
		select {
		case <-dead:
			return
		case <-tick.C: // system monitor numbers for the robot's monitor mode
			if !write(sys.line()) {
				return
			}
		case m := <-msgs:
			if strings.HasPrefix(m, "@usage") {
				cacheUsage(m)
				key := reAtNow.ReplaceAllString(m, "")
				usageMu.Lock()
				skip := key == lastUsage && time.Since(lastSentAt) < 2*time.Minute
				if !skip {
					lastUsage, lastSentAt = key, time.Now()
				}
				usageMu.Unlock()
				if skip {
					continue
				}
			}
			if !write(m) {
				return
			}
		}
	}
}

// ---------- finding the robot ----------

func candidatePorts() []string {
	var first, rest []string
	if list, err := enumerator.GetDetailedPortsList(); err == nil {
		for _, p := range list {
			if runtime.GOOS == "darwin" && strings.HasPrefix(p.Name, "/dev/tty.") {
				continue // use the /dev/cu.* twin on macOS
			}
			if p.IsUSB && strings.EqualFold(p.VID, "303A") { // Espressif
				first = append(first, p.Name)
			} else if p.IsUSB {
				rest = append(rest, p.Name)
			}
		}
	}
	if len(first)+len(rest) == 0 { // enumeration failed: try plain port names
		names, _ := serial.GetPortsList()
		for _, n := range names {
			if runtime.GOOS == "darwin" && strings.HasPrefix(n, "/dev/tty.") {
				continue
			}
			if strings.Contains(n, "usbmodem") || strings.Contains(n, "ttyACM") || strings.HasPrefix(n, "COM") {
				rest = append(rest, n)
			}
		}
	}
	return append(first, rest...)
}

// findRobot opens each candidate port and keeps the one that answers @hello with @deskpet
func findRobot() (serial.Port, string) {
	for _, name := range candidatePorts() {
		p, err := serial.Open(name, &serial.Mode{
			BaudRate:          115200,
			InitialStatusBits: &serial.ModemOutputBits{DTR: true, RTS: true}, // no reset
		})
		if err != nil {
			continue
		}
		_ = p.SetReadTimeout(200 * time.Millisecond)
		if _, err := p.Write([]byte("@hello\n")); err != nil {
			p.Close()
			continue
		}
		var got strings.Builder
		buf := make([]byte, 256)
		deadline := time.Now().Add(2500 * time.Millisecond)
		for time.Now().Before(deadline) && !strings.Contains(got.String(), "@deskpet") {
			n, err := p.Read(buf)
			if err != nil {
				break
			}
			got.Write(buf[:n])
		}
		if strings.Contains(got.String(), "@deskpet") {
			return p, name
		}
		p.Close()
	}
	return nil, ""
}

func portStillThere(port serial.Port) bool {
	name := robotPort()
	if name == "" {
		return true
	}
	for _, n := range candidatePorts() {
		if n == name {
			return true
		}
	}
	return false
}
