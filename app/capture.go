package main

// `deskpet capture <folder>`: puts the robot into each of its looks and saves a screenshot
// of its real screen (PNG) for manuals and the website. Needs robot firmware 5 or later.
// The bridge is paused while capturing and started again afterwards; the robot restarts at the end.

import (
	"bytes"
	"errors"
	"fmt"
	"image"
	"image/color"
	"image/gif"
	"image/png"
	"os"
	"path/filepath"
	"sort"
	"strconv"
	"strings"
	"time"

	"go.bug.st/serial"
)

type shotStep struct {
	name   string   // file name (without .png / .gif)
	cmds   []string // lines sent before the screenshot
	waitM  int      // ms to wait before the screenshot
	frames int      // GIF only: number of frames (0 = 24)
	every  int      // GIF only: send `during` every N frames (games: a tap)
	during []string
	after  []string // GIF only: sent after waitM, just before recording
}

func captureSteps() []shotStep {
	now := time.Now().Unix()
	usage := func(p5, p7 float64) string {
		return fmt.Sprintf("@usage s5=%.0f r5=%d t5=8:40%%20PM s7=%.0f r7=%d t7=Sat%%205:00%%20PM at=%d now=%d", p5, now+3*3600, p7, now+2*86400, now, now)
	}
	cc := func(s, extra string) string { return "@cc s=" + s + " id=shot " + extra }
	return []shotStep{
		// pet
		{name: "pet-01-normal", cmds: []string{"wake", "ccreset", "sys off", "menu", "game off"}, waitM: 2500},
		{name: "pet-02-curious", cmds: []string{"tap 1"}, waitM: 500},
		{name: "pet-03-laugh", cmds: []string{"tap 3"}, waitM: 700},
		{name: "pet-04-annoyed", cmds: []string{"tap 5"}, waitM: 900},
		{name: "pet-05-dizzy", cmds: []string{"tap 7"}, waitM: 900},
		{name: "pet-06-petting", cmds: []string{"pet"}, waitM: 300},
		{name: "pet-07-asleep", cmds: []string{"sleep"}, waitM: 2500},
		// Claude Code
		{name: "claude-01-thinking", cmds: []string{"wake", "ccreset", usage(28, 66), cc("thinking", "")}, waitM: 2500},
		{name: "claude-02-working", cmds: []string{cc("working", "tool=Bash")}, waitM: 1800},
		{name: "claude-03-question", cmds: []string{cc("waiting", "kind=q")}, waitM: 1500},
		{name: "claude-04-permission", cmds: []string{cc("waiting", "kind=p")}, waitM: 1500},
		{name: "claude-05-done", cmds: []string{cc("done", "")}, waitM: 1200},
		{name: "claude-06-on-fire", cmds: []string{usage(95, 70), cc("working", "tool=Edit")}, waitM: 1800},
		{name: "claude-07-maxed-out", cmds: []string{usage(100, 80), cc("working", "tool=Edit")}, waitM: 1800},
		{name: "claude-08-usage-screen", cmds: []string{usage(28, 66), cc("working", "tool=Bash"), "usage"}, waitM: 1200},
		// Codex
		{name: "codex-01-thinking", cmds: []string{"ccreset", usage(28, 66), cc("thinking", "src=codex")}, waitM: 2500},
		{name: "codex-02-working", cmds: []string{cc("working", "tool=Bash src=codex")}, waitM: 1800},
		{name: "codex-03-permission", cmds: []string{cc("waiting", "kind=p src=codex")}, waitM: 1500},
		{name: "codex-04-done", cmds: []string{cc("done", "src=codex")}, waitM: 1200},
		// monitor
		{name: "monitor", cmds: []string{"ccreset", "sys on", sysLine(), sysLine(), sysLine()}, waitM: 2500},
		// menus and apps
		{name: "menu-main", cmds: []string{"sys off", "menu"}, waitM: 800},
		{name: "menu-games", cmds: []string{"game"}, waitM: 800},
		{name: "game-hop", cmds: []string{"game hop"}, waitM: 700},
		{name: "game-fly", cmds: []string{"game fly"}, waitM: 700},
		{name: "game-stack", cmds: []string{"game stack"}, waitM: 700},
		{name: "game-quick", cmds: []string{"game quick"}, waitM: 700},
		{name: "game-fish", cmds: []string{"game fish"}, waitM: 700},
		{name: "focus", cmds: []string{"game off", "focus"}, waitM: 800},
		{name: "settings", cmds: []string{"menu", "settings"}, waitM: 800},
		{name: "break-reminder", cmds: []string{"menu", "game off", "breaknow"}, waitM: 2500},
		{name: "volume", cmds: []string{"apptap", "tap 6"}, waitM: 600},
	}
}

// sysLine is a sample @sys message (the bridge, which normally sends them, is paused while capturing)
func sysLine() string {
	time.Sleep(300 * time.Millisecond)
	return "@sys cpu=27.0 ram=68.0 gpu=38 disk=64 up=12288 dn=1468006 bat=86 chg=1 tc=-1 idle=3 clk=" + time.Now().Format("15:04")
}

func runCapture(dir string, asGIF bool) error {
	if dir == "" {
		dir = "deskpet-screens"
	}
	if err := os.MkdirAll(dir, 0o755); err != nil {
		return err
	}
	_ = serviceStop()
	defer func() { _ = serviceStart() }()
	time.Sleep(500 * time.Millisecond)
	port, fw := findRobotPort()
	if port == "" {
		return errors.New("robot not found")
	}
	if fw < 5 {
		return fmt.Errorf("robot software %d is too old for screenshots (needs 5): run deskpet update-robot", fw)
	}
	p, err := serial.Open(port, &serial.Mode{BaudRate: 115200, InitialStatusBits: &serial.ModemOutputBits{DTR: true, RTS: true}})
	if err != nil {
		return err
	}
	defer p.Close()
	_ = p.SetReadTimeout(100 * time.Millisecond)
	send := func(s string) { _, _ = p.Write([]byte(s + "\n")); time.Sleep(60 * time.Millisecond) }

	steps := captureSteps()
	if asGIF {
		steps = gifSteps()
	}
	for _, st := range steps {
		for _, c := range st.cmds {
			send(c)
		}
		time.Sleep(time.Duration(st.waitM) * time.Millisecond)
		for _, c := range st.after {
			send(c)
		}
		_ = p.ResetInputBuffer()
		if asGIF {
			if err := recordGIF(p, st, send, filepath.Join(dir, st.name+".gif")); err != nil {
				return fmt.Errorf("%s: %w", st.name, err)
			}
			fmt.Println("saved", st.name+".gif")
			continue
		}
		img, err := grabShot(p)
		if err != nil {
			return fmt.Errorf("%s: %w", st.name, err)
		}
		f, err := os.Create(filepath.Join(dir, st.name+".png"))
		if err != nil {
			return err
		}
		_ = png.Encode(f, img)
		f.Close()
		fmt.Println("saved", st.name+".png")
	}
	// leave the robot as it was: restart it
	send("game off")
	l := &romLoader{p: p}
	l.hardReset()
	return nil
}

// grabShot asks for one frame ("@shot W H\n" + W*H*2 bytes RGB565 little-endian)
func grabShot(p serial.Port) (image.Image, error) {
	_, _ = p.Write([]byte("shot\n"))
	var buf []byte
	tmp := make([]byte, 8192)
	deadline := time.Now().Add(8 * time.Second)
	w, h, start := 0, 0, -1
	for time.Now().Before(deadline) {
		n, err := p.Read(tmp)
		if err != nil {
			return nil, err
		}
		buf = append(buf, tmp[:n]...)
		if start < 0 {
			i := bytes.Index(buf, []byte("@shot "))
			if i < 0 {
				continue
			}
			j := bytes.IndexByte(buf[i:], '\n')
			if j < 0 {
				continue
			}
			f := strings.Fields(string(buf[i+6 : i+j]))
			if len(f) != 2 {
				return nil, errors.New("bad header")
			}
			w, _ = strconv.Atoi(f[0])
			h, _ = strconv.Atoi(f[1])
			start = i + j + 1
		}
		if start >= 0 && len(buf)-start >= w*h*2 {
			px := buf[start : start+w*h*2]
			img := image.NewRGBA(image.Rect(0, 0, w, h))
			for y := 0; y < h; y++ {
				for x := 0; x < w; x++ {
					k := (y*w + x) * 2
					v := uint16(px[k]) | uint16(px[k+1])<<8
					r := uint8((v>>11)&31) << 3
					g := uint8((v>>5)&63) << 2
					b := uint8(v&31) << 3
					img.Set(x, y, color.RGBA{r | r>>5, g | g>>6, b | b>>5, 255})
				}
			}
			return img, nil
		}
	}
	return nil, errors.New("no screenshot from the robot")
}

// recordGIF grabs frames as fast as the USB link allows and keeps the real timing between them
// grabRLE asks for one run-length coded frame ("@shotr W H LEN\n" + LEN bytes of [count][lo][hi])
func grabRLE(p serial.Port) (image.Image, error) {
	_, _ = p.Write([]byte("shotr\n"))
	var buf []byte
	tmp := make([]byte, 16384)
	deadline := time.Now().Add(1500 * time.Millisecond)
	w, h, ln, start := 0, 0, 0, -1
	for time.Now().Before(deadline) {
		n, err := p.Read(tmp)
		if err != nil {
			return nil, err
		}
		buf = append(buf, tmp[:n]...)
		if start < 0 {
			i := bytes.Index(buf, []byte("@shotr "))
			if i < 0 {
				continue
			}
			j := bytes.IndexByte(buf[i:], '\n')
			if j < 0 {
				continue
			}
			f := strings.Fields(string(buf[i+7 : i+j]))
			if len(f) != 3 {
				return nil, errors.New("bad header")
			}
			w, _ = strconv.Atoi(f[0])
			h, _ = strconv.Atoi(f[1])
			ln, _ = strconv.Atoi(f[2])
			start = i + j + 1
		}
		if start >= 0 && len(buf)-start >= ln {
			img := image.NewRGBA(image.Rect(0, 0, w, h))
			px := 0
			for k := start; k+2 < start+ln+1 && px < w*h; k += 3 {
				cnt := int(buf[k])
				v := uint16(buf[k+1]) | uint16(buf[k+2])<<8
				r := uint8((v>>11)&31) << 3
				g := uint8((v>>5)&63) << 2
				b := uint8(v&31) << 3
				for c := 0; c < cnt && px < w*h; c++ {
					o := px * 4
					img.Pix[o], img.Pix[o+1], img.Pix[o+2], img.Pix[o+3] = r|r>>5, g|g>>6, b|b>>5, 255
					px++
				}
			}
			return img, nil
		}
	}
	return nil, fmt.Errorf("no screenshot from the robot (got %d bytes: %q)", len(buf), firstBytes(buf, 120))
}

func firstBytes(b []byte, n int) string {
	if len(b) > n {
		b = b[:n]
	}
	return string(b)
}

func recordGIF(p serial.Port, st shotStep, send func(string), path string) error {
	n := st.frames
	if n == 0 {
		n = 24
	}
	var frames []image.Image
	var delays []int
	last := time.Now()
	for i := 0; i < n; i++ {
		if st.every > 0 && i > 0 && i%st.every == 0 {
			for _, c := range st.during {
				send(c)
			}
		}
		var img image.Image
		var err error
		for try := 0; try < 4; try++ { // the USB link sometimes drops a few bytes: ask again
			time.Sleep(time.Duration(try) * 50 * time.Millisecond)
			_ = p.ResetInputBuffer()
			if img, err = grabRLE(p); err == nil {
				break
			}
		}
		if err != nil {
			return err
		}
		now := time.Now()
		if i > 0 {
			delays = append(delays, int(now.Sub(last).Milliseconds()/10))
		}
		last = now
		frames = append(frames, img)
	}
	delays = append(delays, 30)
	// palette: the robot's screens use few colours; keep the 256 most used ones
	count := map[color.RGBA]int{}
	for _, f := range frames {
		m := f.(*image.RGBA)
		for i := 0; i < len(m.Pix); i += 4 {
			count[color.RGBA{m.Pix[i], m.Pix[i+1], m.Pix[i+2], 255}]++
		}
	}
	cols := make([]color.RGBA, 0, len(count))
	for c := range count {
		cols = append(cols, c)
	}
	sort.Slice(cols, func(a, b int) bool { return count[cols[a]] > count[cols[b]] })
	if len(cols) > 256 {
		cols = cols[:256]
	}
	pal := make(color.Palette, len(cols))
	idx := make(map[color.RGBA]uint8, len(cols))
	for i, c := range cols {
		pal[i] = c
		idx[c] = uint8(i)
	}
	out := &gif.GIF{LoopCount: 0}
	for k, f := range frames {
		m := f.(*image.RGBA)
		pm := image.NewPaletted(m.Rect, pal)
		for y := 0; y < m.Rect.Dy(); y++ {
			for x := 0; x < m.Rect.Dx(); x++ {
				o := y*m.Stride + x*4
				c := color.RGBA{m.Pix[o], m.Pix[o+1], m.Pix[o+2], 255}
				if j, ok := idx[c]; ok {
					pm.Pix[y*pm.Stride+x] = j
				} else {
					pm.Pix[y*pm.Stride+x] = uint8(pal.Index(c))
				}
			}
		}
		d := delays[k]
		if d < 2 {
			d = 2
		}
		out.Image = append(out.Image, pm)
		out.Delay = append(out.Delay, d)
	}
	fh, err := os.Create(path)
	if err != nil {
		return err
	}
	defer fh.Close()
	return gif.EncodeAll(fh, out)
}

func gifSteps() []shotStep {
	now := time.Now().Unix()
	usage := func(p5, p7 float64) string {
		return fmt.Sprintf("@usage s5=%.0f r5=%d t5=8:40%%20PM s7=%.0f r7=%d t7=Sat%%205:00%%20PM at=%d now=%d", p5, now+3*3600, p7, now+2*86400, now, now)
	}
	cc := func(s, extra string) string { return "@cc s=" + s + " id=shot " + extra }
	sys := func() string {
		return fmt.Sprintf("@sys cpu=%d ram=68 gpu=%d disk=64 up=%d dn=1468006 bat=86 chg=1 tc=-1 idle=3 clk=%s",
			20+time.Now().Nanosecond()%45, 25+time.Now().Nanosecond()%30, 9000+time.Now().Nanosecond()%9000, time.Now().Format("15:04"))
	}
	return []shotStep{
		{name: "pet-normal", cmds: []string{"wake", "ccreset", "sys off", "menu", "game off"}, waitM: 1500, frames: 40},
		{name: "pet-laugh", cmds: []string{"tap 3"}, waitM: 100, frames: 24},
		{name: "pet-annoyed", cmds: []string{"tap 5"}, waitM: 100, frames: 24},
		{name: "pet-dizzy", cmds: []string{"tap 7"}, waitM: 100, frames: 28},
		{name: "pet-asleep", cmds: []string{"sleep"}, waitM: 1500, frames: 30},
		{name: "claude-thinking", cmds: []string{"wake", "ccreset", usage(28, 66), cc("thinking", "")}, waitM: 1500, frames: 30},
		{name: "claude-working", cmds: []string{cc("working", "tool=Bash")}, waitM: 800, frames: 30},
		{name: "claude-question", cmds: []string{cc("waiting", "kind=q")}, waitM: 400, frames: 24},
		{name: "claude-permission", cmds: []string{cc("waiting", "kind=p")}, waitM: 400, frames: 24},
		{name: "claude-done", cmds: []string{cc("done", "")}, waitM: 200, frames: 20},
		{name: "claude-on-fire", cmds: []string{usage(95, 70), cc("working", "tool=Edit")}, waitM: 800, frames: 30},
		{name: "claude-maxed-out", cmds: []string{usage(100, 80), cc("working", "tool=Edit")}, waitM: 800, frames: 30},
		{name: "codex-thinking", cmds: []string{"ccreset", usage(28, 66), cc("thinking", "src=codex")}, waitM: 1500, frames: 30},
		{name: "codex-working", cmds: []string{cc("working", "tool=Bash src=codex")}, waitM: 800, frames: 30},
		{name: "codex-permission", cmds: []string{cc("waiting", "kind=p src=codex")}, waitM: 400, frames: 24},
		{name: "codex-done", cmds: []string{cc("done", "src=codex")}, waitM: 200, frames: 20},
		{name: "monitor", cmds: []string{"ccreset", "sys on", sys(), sys(), sys(), sys()}, waitM: 600, frames: 30, every: 3, during: []string{sys()}},
		{name: "menu", cmds: []string{"sys off", "menu"}, waitM: 400, frames: 30, every: 7, during: []string{"apptap"}},
		{name: "game-hop", cmds: []string{"game hop", "game tap"}, waitM: 200, frames: 50, every: 5, during: []string{"game tap"}},
		{name: "game-fly", cmds: []string{"game fly", "game tap"}, waitM: 100, frames: 50, every: 3, during: []string{"game tap"}},
		{name: "game-stack", cmds: []string{"game stack", "game tap"}, waitM: 200, frames: 50, every: 6, during: []string{"game tap"}},
		{name: "game-fish", cmds: []string{"game fish", "game tap"}, waitM: 200, frames: 50, every: 9, during: []string{"game tap"}},
		{name: "focus", cmds: []string{"game off", "focus 20"}, waitM: 600, after: []string{"apptap"}, frames: 40},
		{name: "break-reminder", cmds: []string{"menu", "game off", sys(), "breaknow", sys()}, waitM: 1500, frames: 24, every: 4, during: []string{sys()}},
	}
}
