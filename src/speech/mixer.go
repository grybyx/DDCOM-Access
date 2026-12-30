package main

import (
	"math"
	"math/rand"
	"strconv"
	"sync"
	"sync/atomic"
	"syscall"
	"time"
	"unsafe"
)

const (
	sampleRate = 44100
	bufFrames  = 1024
	nBuffers   = 4
)

var (
	winmm              = syscall.NewLazyDLL("winmm.dll")
	procWaveOutOpen    = winmm.NewProc("waveOutOpen")
	procWaveOutPrepare = winmm.NewProc("waveOutPrepareHeader")
	procWaveOutWrite   = winmm.NewProc("waveOutWrite")
)

type waveFormat struct {
	FormatTag      uint16
	Channels       uint16
	SamplesPerSec  uint32
	AvgBytesPerSec uint32
	BlockAlign     uint16
	BitsPerSample  uint16
	CbSize         uint16
}

type waveHdr struct {
	Data          uintptr
	BufferLength  uint32
	BytesRecorded uint32
	User          uintptr
	Flags         uint32
	Loops         uint32
	Next          uintptr
	Reserved      uintptr
}

type tone struct {
	f0, f1 float64
	length int
	pos    int
	delay  int
	panL   float64
	panR   float64
	vol    float64
	wave   int
	phase  float64
}

var (
	toneMu  sync.Mutex
	tones   []*tone
	nActive int32
)

func tonesActive() bool { return atomic.LoadInt32(&nActive) > 0 }

// playToneCmd: freq ms pan(-100..100) vol(0..100) wave endfreq delay
func playToneCmd(a []string) {
	if len(a) < 4 {
		return
	}
	g := func(i int, d int) int {
		if i < len(a) {
			v, err := strconv.Atoi(a[i])
			if err == nil {
				return v
			}
		}
		return d
	}
	f := float64(g(0, 440))
	ms := g(1, 100)
	pan := float64(g(2, 0)) / 100
	vol := float64(g(3, 70)) / 100
	wave := g(4, 0)
	ef := float64(g(5, 0))
	delay := g(6, 0)
	if ef <= 0 {
		ef = f
	}
	if pan < -1 {
		pan = -1
	}
	if pan > 1 {
		pan = 1
	}
	// stronger than linear: the side must be clearly audible
	sp := math.Copysign(math.Sqrt(math.Abs(pan)), pan)
	angle := (sp + 1) * math.Pi / 4
	t := &tone{f0: f, f1: ef, length: ms * sampleRate / 1000, delay: delay * sampleRate / 1000,
		panL: math.Cos(angle) * math.Sqrt2, panR: math.Sin(angle) * math.Sqrt2, vol: vol * 0.5, wave: wave}
	if t.panL > 1 {
		t.panL = 1
	}
	if t.panR > 1 {
		t.panR = 1
	}
	toneMu.Lock()
	if len(tones) < 96 {
		tones = append(tones, t)
	}
	toneMu.Unlock()
}

func mix(out []int16) {
	toneMu.Lock()
	defer toneMu.Unlock()
	for i := range out {
		out[i] = 0
	}
	active := 0
	keep := tones[:0]
	for _, t := range tones {
		for f := 0; f < bufFrames; f++ {
			if t.delay > 0 {
				t.delay--
				continue
			}
			if t.pos >= t.length {
				break
			}
			p := float64(t.pos) / float64(t.length)
			freq := t.f0 + (t.f1-t.f0)*p
			t.phase += freq / sampleRate
			if t.phase >= 1 {
				t.phase -= math.Floor(t.phase)
			}
			var s float64
			switch t.wave {
			case 1: // triangle
				s = 4*math.Abs(t.phase-0.5) - 1
			case 2: // square
				if t.phase < 0.5 {
					s = 0.6
				} else {
					s = -0.6
				}
			case 3: // noise
				s = rand.Float64()*2 - 1
			case 4: // sawtooth
				s = (2*t.phase - 1) * 0.6
			case 5: // bell: fundamental with inharmonic partial, dying away
				s = (0.7*math.Sin(2*math.Pi*t.phase) + 0.3*math.Sin(2*math.Pi*2.76*float64(t.pos)*freq/sampleRate)) * math.Exp(-3*p)
			default:
				s = math.Sin(2 * math.Pi * t.phase)
			}
			// envelope: 4 ms attack, 8 ms release
			env := 1.0
			att := float64(sampleRate) * 0.004
			rel := float64(sampleRate) * 0.008
			if float64(t.pos) < att {
				env = float64(t.pos) / att
			}
			if r := float64(t.length - t.pos); r < rel {
				env = math.Min(env, r/rel)
			}
			s *= env * t.vol * 32767
			l := float64(out[2*f]) + s*t.panL
			r := float64(out[2*f+1]) + s*t.panR
			out[2*f] = clamp16(l)
			out[2*f+1] = clamp16(r)
			t.pos++
		}
		if t.pos < t.length {
			keep = append(keep, t)
			if t.delay == 0 {
				active++
			}
		}
	}
	tones = keep
	atomic.StoreInt32(&nActive, int32(active))
}

func clamp16(v float64) int16 {
	if v > 32767 {
		return 32767
	}
	if v < -32768 {
		return -32768
	}
	return int16(v)
}

func startMixer() {
	go func() {
		runtime_lock()
		wf := waveFormat{FormatTag: 1, Channels: 2, SamplesPerSec: sampleRate, AvgBytesPerSec: sampleRate * 4, BlockAlign: 4, BitsPerSample: 16}
		var h uintptr
		r, _, _ := procWaveOutOpen.Call(uintptr(unsafe.Pointer(&h)), 0xFFFFFFFF, uintptr(unsafe.Pointer(&wf)), 0, 0, 0)
		if r != 0 {
			logf("waveOutOpen fehlgeschlagen: %d", r)
			return
		}
		bufs := make([][]int16, nBuffers)
		hdrs := make([]*waveHdr, nBuffers)
		for i := 0; i < nBuffers; i++ {
			bufs[i] = make([]int16, bufFrames*2)
			hdrs[i] = &waveHdr{Data: uintptr(unsafe.Pointer(&bufs[i][0])), BufferLength: bufFrames * 4}
			procWaveOutPrepare.Call(h, uintptr(unsafe.Pointer(hdrs[i])), unsafe.Sizeof(waveHdr{}))
			hdrs[i].Flags |= 1 // WHDR_DONE: free to fill
		}
		logf("Ton-Mixer bereit")
		for {
			for i := 0; i < nBuffers; i++ {
				if hdrs[i].Flags&1 != 0 {
					mix(bufs[i])
					hdrs[i].Flags &^= 1
					procWaveOutWrite.Call(h, uintptr(unsafe.Pointer(hdrs[i])), unsafe.Sizeof(waveHdr{}))
				}
			}
			time.Sleep(4 * time.Millisecond)
		}
	}()
}
