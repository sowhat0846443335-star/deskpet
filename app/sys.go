package main

// System monitor: CPU, RAM, GPU, disk, network, battery and CPU temperature of this computer,
// sent to the robot every 2 s as one line:
//   @sys cpu=23.5 ram=61.0 gpu=12 disk=88 up=1234 dn=5678 bat=85 chg=1 tc=54 idle=3 clk=13:45
// idle = seconds since the last keyboard / mouse input (break reminder, "welcome back")
// Unknown values are -1 (e.g. no battery, no readable GPU or temperature).

import (
	"fmt"
	"os"
	"os/exec"
	"regexp"
	"runtime"
	"strconv"
	"strings"
	"sync"
	"time"

	"github.com/shirou/gopsutil/v4/cpu"
	"github.com/shirou/gopsutil/v4/disk"
	"github.com/shirou/gopsutil/v4/mem"
	"github.com/shirou/gopsutil/v4/net"
	"github.com/shirou/gopsutil/v4/sensors"
)

type sysSampler struct {
	lastNet  time.Time
	lastUp   uint64
	lastDn   uint64
	slowMu   sync.Mutex
	bat, chg float64 // refreshed slowly (battery / temperature commands are slow on some systems)
	temp     float64
	slowAt   time.Time
}

func newSysSampler() *sysSampler {
	s := &sysSampler{bat: -1, chg: -1, temp: -1}
	_, _ = cpu.Percent(0, false) // prime the CPU counter
	return s
}

func (s *sysSampler) line() string {
	cpuP := -1.0
	if v, err := cpu.Percent(0, false); err == nil && len(v) > 0 {
		cpuP = v[0]
	}
	ramP := -1.0
	if m, err := mem.VirtualMemory(); err == nil {
		ramP = m.UsedPercent
	}
	diskP := -1.0
	root := "/"
	if runtime.GOOS == "windows" {
		root = os.Getenv("SystemDrive") + `\`
	} else if runtime.GOOS == "darwin" {
		root = "/System/Volumes/Data" // the user's data volume (the "/" volume is the read-only system)
	}
	if d, err := disk.Usage(root); err == nil {
		diskP = d.UsedPercent
	} else if d, err := disk.Usage("/"); err == nil {
		diskP = d.UsedPercent
	}
	up, dn := -1.0, -1.0
	if c, err := net.IOCounters(false); err == nil && len(c) > 0 {
		now := time.Now()
		if !s.lastNet.IsZero() {
			dt := now.Sub(s.lastNet).Seconds()
			if dt > 0 && c[0].BytesSent >= s.lastUp && c[0].BytesRecv >= s.lastDn {
				up = float64(c[0].BytesSent-s.lastUp) / dt
				dn = float64(c[0].BytesRecv-s.lastDn) / dt
			}
		}
		s.lastNet, s.lastUp, s.lastDn = now, c[0].BytesSent, c[0].BytesRecv
	}
	gpu := gpuPercent()

	s.slowMu.Lock()
	if time.Since(s.slowAt) > 30*time.Second {
		s.slowAt = time.Now()
		go s.refreshSlow()
	}
	bat, chg, temp := s.bat, s.chg, s.temp
	s.slowMu.Unlock()

	return fmt.Sprintf("@sys cpu=%.1f ram=%.1f gpu=%.0f disk=%.0f up=%.0f dn=%.0f bat=%.0f chg=%.0f tc=%.0f idle=%.0f clk=%s",
		cpuP, ramP, gpu, diskP, up, dn, bat, chg, temp, idleSeconds(), time.Now().Format("15:04"))
}

func (s *sysSampler) refreshSlow() {
	bat, chg := battery()
	temp := cpuTemp()
	s.slowMu.Lock()
	s.bat, s.chg, s.temp = bat, chg, temp
	s.slowMu.Unlock()
}

var (
	reGPU  = regexp.MustCompile(`"Device Utilization %"=(\d+)`)
	reBatt = regexp.MustCompile(`(\d+)%;\s*([a-zA-Z ]+);`)
)

// GPU busy %: Apple Silicon/Intel Macs via IOAccelerator, NVIDIA via nvidia-smi, AMD on Linux via sysfs
func gpuPercent() float64 {
	switch runtime.GOOS {
	case "darwin":
		out, err := quiet(exec.Command("ioreg", "-r", "-d", "1", "-w", "0", "-c", "IOAccelerator")).Output()
		if err == nil {
			best := -1.0
			for _, m := range reGPU.FindAllStringSubmatch(string(out), -1) {
				if v, err := strconv.ParseFloat(m[1], 64); err == nil && v > best {
					best = v
				}
			}
			return best
		}
	case "linux":
		for _, p := range []string{"/sys/class/drm/card0/device/gpu_busy_percent", "/sys/class/drm/card1/device/gpu_busy_percent"} {
			if b, err := os.ReadFile(p); err == nil {
				if v, err := strconv.ParseFloat(strings.TrimSpace(string(b)), 64); err == nil {
					return v
				}
			}
		}
	}
	if path, err := exec.LookPath("nvidia-smi"); err == nil {
		out, err := quiet(exec.Command(path, "--query-gpu=utilization.gpu", "--format=csv,noheader,nounits")).Output()
		if err == nil {
			if v, err := strconv.ParseFloat(strings.TrimSpace(strings.Split(string(out), "\n")[0]), 64); err == nil {
				return v
			}
		}
	}
	return -1
}

// battery %, charging (1/0); -1 when there is no battery
func battery() (float64, float64) {
	switch runtime.GOOS {
	case "darwin":
		out, err := quiet(exec.Command("pmset", "-g", "batt")).Output()
		if err != nil {
			return -1, -1
		}
		m := reBatt.FindStringSubmatch(string(out))
		if m == nil {
			return -1, -1
		}
		v, _ := strconv.ParseFloat(m[1], 64)
		st := strings.ToLower(m[2])
		chg := 0.0
		if strings.Contains(st, "charg") && !strings.Contains(st, "discharg") || strings.Contains(st, "charged") {
			chg = 1
		}
		return v, chg
	case "linux":
		for _, n := range []string{"BAT0", "BAT1"} {
			b, err := os.ReadFile("/sys/class/power_supply/" + n + "/capacity")
			if err != nil {
				continue
			}
			v, _ := strconv.ParseFloat(strings.TrimSpace(string(b)), 64)
			st, _ := os.ReadFile("/sys/class/power_supply/" + n + "/status")
			chg := 0.0
			if s := strings.TrimSpace(string(st)); s == "Charging" || s == "Full" {
				chg = 1
			}
			return v, chg
		}
	case "windows":
		out, err := quiet(exec.Command("powershell", "-NoProfile", "-Command",
			"$b=Get-CimInstance Win32_Battery; if ($b) { \"$($b.EstimatedChargeRemaining) $($b.BatteryStatus)\" }")).Output()
		if err == nil {
			f := strings.Fields(string(out))
			if len(f) == 2 {
				v, _ := strconv.ParseFloat(f[0], 64)
				st, _ := strconv.Atoi(f[1])
				chg := 0.0
				if st == 2 || st >= 6 && st <= 9 { // on AC / charging states
					chg = 1
				}
				return v, chg
			}
		}
	}
	return -1, -1
}

// hottest CPU-ish sensor, when the OS lets us read one without admin rights
func cpuTemp() float64 {
	temps, _ := sensors.SensorsTemperatures()
	best := -1.0
	for _, t := range temps {
		k := strings.ToLower(t.SensorKey)
		if t.Temperature <= 0 || t.Temperature > 120 {
			continue
		}
		if strings.Contains(k, "cpu") || strings.Contains(k, "core") || strings.Contains(k, "package") ||
			strings.Contains(k, "tdie") || strings.Contains(k, "tctl") || strings.Contains(k, "soc") || strings.Contains(k, "pmu") {
			if t.Temperature > best {
				best = t.Temperature
			}
		}
	}
	return best
}
