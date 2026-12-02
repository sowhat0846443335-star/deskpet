package main

// Robot firmware update over USB: a small implementation of the ESP32 ROM serial bootloader
// protocol (the one esptool uses), for the ESP32-C6's built-in USB-Serial/JTAG port.
// Only the app at 0x10000 is written; the bootloader and partition table are never touched,
// so an interrupted update can always be retried (the ROM download mode cannot be erased).

import (
	"bytes"
	"crypto/md5"
	_ "embed"
	"encoding/binary"
	"encoding/hex"
	"errors"
	"fmt"
	"os"
	"runtime"
	"strconv"
	"strings"
	"time"

	"go.bug.st/serial"
	"go.bug.st/serial/enumerator"
)

//go:embed firmware/desk-pet.bin
var firmwareBin []byte

//go:embed firmware/version.txt
var firmwareVersionTxt string

func firmwareVersion() int {
	v, _ := strconv.Atoi(strings.TrimSpace(firmwareVersionTxt))
	return v
}

const (
	appOffset    = 0x10000
	flashSize    = 4 << 20
	romBlockSize = 0x400

	cmdFlashBegin = 0x02
	cmdFlashData  = 0x03
	cmdFlashEnd   = 0x04
	cmdSync       = 0x08
	cmdSetParams  = 0x0B
	cmdSpiAttach  = 0x0D
	cmdFlashMD5   = 0x13
)

type romLoader struct {
	p   serial.Port
	buf []byte
}

// ---- SLIP framing ----
func slip(pkt []byte) []byte {
	out := []byte{0xC0}
	for _, b := range pkt {
		switch b {
		case 0xC0:
			out = append(out, 0xDB, 0xDC)
		case 0xDB:
			out = append(out, 0xDB, 0xDD)
		default:
			out = append(out, b)
		}
	}
	return append(out, 0xC0)
}

// readFrame returns the next SLIP frame (unescaped), or an error after timeout
func (l *romLoader) readFrame(timeout time.Duration) ([]byte, error) {
	deadline := time.Now().Add(timeout)
	tmp := make([]byte, 4096)
	for {
		// a complete frame in the buffer?
		if s := bytes.IndexByte(l.buf, 0xC0); s >= 0 {
			if e := bytes.IndexByte(l.buf[s+1:], 0xC0); e >= 0 {
				raw := l.buf[s+1 : s+1+e]
				l.buf = l.buf[s+1+e:] // keep the closing 0xC0 as a possible opener
				if len(raw) == 0 {
					continue
				}
				var f []byte
				for i := 0; i < len(raw); i++ {
					if raw[i] == 0xDB && i+1 < len(raw) {
						i++
						if raw[i] == 0xDC {
							f = append(f, 0xC0)
						} else {
							f = append(f, 0xDB)
						}
					} else {
						f = append(f, raw[i])
					}
				}
				return f, nil
			}
		}
		if time.Now().After(deadline) {
			return nil, errors.New("no answer from the robot")
		}
		n, err := l.p.Read(tmp)
		if err != nil {
			return nil, err
		}
		l.buf = append(l.buf, tmp[:n]...)
	}
}

// command sends one request and waits for its response; returns (value, data)
func (l *romLoader) command(op byte, data []byte, chk uint32, timeout time.Duration) (uint32, []byte, error) {
	pkt := make([]byte, 8, 8+len(data))
	pkt[0] = 0x00
	pkt[1] = op
	binary.LittleEndian.PutUint16(pkt[2:], uint16(len(data)))
	binary.LittleEndian.PutUint32(pkt[4:], chk)
	pkt = append(pkt, data...)
	// the ROM's USB-Serial/JTAG receiver drops bytes when a big packet arrives in one go:
	// send it in USB-packet-sized pieces
	frame := slip(pkt)
	for i := 0; i < len(frame); i += 64 {
		j := min(i+64, len(frame))
		if _, err := l.p.Write(frame[i:j]); err != nil {
			return 0, nil, err
		}
		if len(frame) > 256 {
			time.Sleep(300 * time.Microsecond)
		}
	}
	deadline := time.Now().Add(timeout)
	for time.Now().Before(deadline) {
		f, err := l.readFrame(time.Until(deadline))
		if err != nil {
			return 0, nil, err
		}
		if len(f) < 8 || f[0] != 0x01 || f[1] != op {
			continue // not ours (e.g. extra SYNC replies)
		}
		val := binary.LittleEndian.Uint32(f[4:])
		body := f[8:]
		if len(body) < 2 {
			return 0, nil, fmt.Errorf("short reply to 0x%02x", op)
		}
		st := body[len(body)-2:] // stub: 2 status bytes; ROM: 4
		if len(body) >= 4 {
			st = body[len(body)-4:]
		}
		if st[0] != 0 {
			return 0, nil, fmt.Errorf("robot refused step 0x%02x (error 0x%02x)", op, st[1])
		}
		return val, body[:len(body)-len(st)], nil
	}
	return 0, nil, fmt.Errorf("no answer to step 0x%02x", op)
}

func le32(vals ...uint32) []byte {
	b := make([]byte, 4*len(vals))
	for i, v := range vals {
		binary.LittleEndian.PutUint32(b[4*i:], v)
	}
	return b
}

// enterBootloader resets the ESP32-C6 into ROM download mode through its USB-Serial/JTAG port
func (l *romLoader) enterBootloader() {
	p := l.p
	_ = p.SetRTS(false)
	_ = p.SetDTR(false)
	time.Sleep(100 * time.Millisecond)
	_ = p.SetDTR(true)
	_ = p.SetRTS(false)
	time.Sleep(100 * time.Millisecond)
	_ = p.SetRTS(true)
	_ = p.SetDTR(false)
	_ = p.SetRTS(true)
	time.Sleep(100 * time.Millisecond)
	_ = p.SetDTR(false)
	_ = p.SetRTS(false)
	time.Sleep(300 * time.Millisecond)
}

func (l *romLoader) hardReset() {
	_ = l.p.SetDTR(false)
	_ = l.p.SetRTS(true)
	time.Sleep(200 * time.Millisecond)
	_ = l.p.SetRTS(false)
}

func (l *romLoader) sync() error {
	data := append([]byte{0x07, 0x07, 0x12, 0x20}, bytes.Repeat([]byte{0x55}, 32)...)
	for i := 0; i < 10; i++ {
		_ = l.p.ResetInputBuffer()
		l.buf = nil
		if _, _, err := l.command(cmdSync, data, 0, 300*time.Millisecond); err == nil {
			time.Sleep(50 * time.Millisecond) // let the other SYNC replies arrive, then drop them
			_ = l.p.ResetInputBuffer()
			l.buf = nil
			return nil
		}
	}
	return errors.New("the robot did not enter update mode")
}

// flashRobot writes the embedded firmware to the robot on portName. progress gets 0..100.
func flashRobot(portName string, progress func(int)) error {
	if len(firmwareBin) < 0x1000 || firmwareBin[0] != 0xE9 {
		return errors.New("this deskpet has no robot firmware inside")
	}
	p, err := serial.Open(portName, &serial.Mode{BaudRate: 115200})
	if err != nil {
		return fmt.Errorf("open %s: %w", portName, err)
	}
	defer p.Close()
	_ = p.SetReadTimeout(50 * time.Millisecond)
	l := &romLoader{p: p}

	var syncErr error
	for attempt := 0; attempt < 3; attempt++ { // reset into the ROM loader and say hello
		l.enterBootloader()
		if syncErr = l.sync(); syncErr == nil {
			break
		}
	}
	if syncErr != nil {
		return syncErr
	}
	if _, _, err := l.command(cmdSpiAttach, make([]byte, 8), 0, 3*time.Second); err != nil {
		return err
	}
	if _, _, err := l.command(cmdSetParams, le32(0, flashSize, 64<<10, 4<<10, 256, 0xFFFF), 0, 3*time.Second); err != nil {
		return err
	}

	img := firmwareBin
	blocks := (len(img) + romBlockSize - 1) / romBlockSize
	eraseTimeout := time.Duration(10+len(img)*40/(1<<20)) * time.Second // ~40 s per MB is plenty
	if _, _, err := l.command(cmdFlashBegin, le32(uint32(len(img)), uint32(blocks), romBlockSize, appOffset, 0), 0, eraseTimeout); err != nil {
		return fmt.Errorf("erase: %w", err)
	}
	for seq := 0; seq < blocks; seq++ {
		chunk := img[seq*romBlockSize:]
		if len(chunk) > romBlockSize {
			chunk = chunk[:romBlockSize]
		}
		block := bytes.Repeat([]byte{0xFF}, romBlockSize)
		copy(block, chunk)
		chk := uint32(0xEF)
		for _, b := range block {
			chk ^= uint32(b)
		}
		data := append(le32(romBlockSize, uint32(seq), 0, 0), block...)
		var err error
		for try := 0; try < 3; try++ {
			if _, _, err = l.command(cmdFlashData, data, chk, 5*time.Second); err == nil {
				break
			}
			if os.Getenv("DESKPET_DEBUG") != "" {
				fmt.Printf("block %d try %d: %v\n", seq, try, err)
			}
		}
		if err != nil {
			return fmt.Errorf("write block %d/%d: %w", seq+1, blocks, err)
		}
		if progress != nil {
			progress((seq + 1) * 100 / blocks)
		}
	}

	// verify what is in flash now (the ROM pads the last block with 0xFF)
	padded := bytes.Repeat([]byte{0xFF}, blocks*romBlockSize)
	copy(padded, img)
	want := md5.Sum(padded)
	_, md, err := l.command(cmdFlashMD5, le32(appOffset, uint32(len(padded)), 0, 0), 0, 30*time.Second)
	if err != nil {
		return fmt.Errorf("verify: %w", err)
	}
	got := strings.ToLower(string(md))
	if len(md) == 16 {
		got = hex.EncodeToString(md)
	}
	if got != hex.EncodeToString(want[:]) {
		return errors.New("verify: the written firmware does not match, please try again")
	}
	_, _, _ = l.command(cmdFlashEnd, le32(1), 0, 2*time.Second) // stay in the loader; we reset below
	l.hardReset()
	return nil
}

// ---- which robots need an update ----

// probeRobot asks the robot on portName for its firmware version (0 = unknown / old)
func probeRobot(portName string) (fw int, ok bool) {
	p, err := serial.Open(portName, &serial.Mode{BaudRate: 115200, InitialStatusBits: &serial.ModemOutputBits{DTR: true, RTS: true}})
	if err != nil {
		return 0, false
	}
	defer p.Close()
	_ = p.SetReadTimeout(200 * time.Millisecond)
	_, _ = p.Write([]byte("@hello\n"))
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
	s := got.String()
	i := strings.Index(s, "@deskpet")
	if i < 0 {
		return 0, false
	}
	line := s[i:]
	if j := strings.IndexByte(line, '\n'); j >= 0 {
		line = line[:j]
	}
	for _, f := range strings.Fields(line) {
		if strings.HasPrefix(f, "fw=") {
			fw, _ = strconv.Atoi(strings.TrimSpace(f[3:]))
		}
	}
	return fw, true
}

// findRobotPort returns the port of a connected Desk Pet and its firmware version (bridge must be stopped)
func findRobotPort() (string, int) {
	for _, name := range candidatePorts() {
		if fw, ok := probeRobot(name); ok {
			return name, fw
		}
	}
	// no answer, but an Espressif USB port is there: a robot whose software is broken
	// (e.g. an interrupted update). Report version 0 so it gets updated.
	if list, err := enumerator.GetDetailedPortsList(); err == nil {
		for _, p := range list {
			if runtime.GOOS == "darwin" && strings.HasPrefix(p.Name, "/dev/tty.") {
				continue
			}
			if p.IsUSB && strings.EqualFold(p.VID, "303A") {
				return p.Name, 0
			}
		}
	}
	return "", 0
}

// waitForRobot waits until the robot answers again after an update
func waitForRobot(timeout time.Duration) int {
	deadline := time.Now().Add(timeout)
	for time.Now().Before(deadline) {
		time.Sleep(1500 * time.Millisecond)
		if _, fw := findRobotPort(); fw > 0 {
			return fw
		}
	}
	return 0
}
