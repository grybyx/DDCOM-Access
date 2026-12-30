package main

import (
	"math"
	"runtime"
	"time"
	"unsafe"
)

func runtime_lock() { runtime.LockOSThread() }

var (
	clsidMMDeviceEnumerator = mustGUID("BCDE0395-E52F-467C-8E3D-C4579291692E")
	iidIMMDeviceEnumerator  = mustGUID("A95664D2-9614-4F35-A746-DE8DB63617E6")
	iidSessionManager2      = mustGUID("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F")
	iidSessionControl2      = mustGUID("BFB7FF88-7239-4FC9-8FA2-07C950BE9C6D")
	iidSimpleAudioVolume    = mustGUID("87CE5498-68D6-44E5-9215-6DA47EF883D8")
)

type duckSession struct {
	vol  uintptr
	orig float32
}

type ducker struct {
	onSpeech bool
	onTones  bool
	level    float32
	sessions []duckSession
	lastScan time.Time
	factor   float32 // current factor 1 = normal
	ducked   bool
}

func newDucker() *ducker {
	return &ducker{onSpeech: true, level: 0.6, factor: 1}
}

func (d *ducker) isDucked() bool { return d.factor < 0.999 }

func (d *ducker) scan() {
	d.lastScan = time.Now()
	if gamePid == 0 {
		return
	}
	en := coCreate(&clsidMMDeviceEnumerator, &iidIMMDeviceEnumerator)
	if en == 0 {
		return
	}
	defer release(en)
	var dev uintptr
	if failed(vcall(en, 4, 0, 1, uintptr(unsafe.Pointer(&dev)))) || dev == 0 { // GetDefaultAudioEndpoint(eRender, eMultimedia)
		return
	}
	defer release(dev)
	var mgr uintptr
	if failed(vcall(dev, 3, uintptr(unsafe.Pointer(&iidSessionManager2)), 23, 0, uintptr(unsafe.Pointer(&mgr)))) || mgr == 0 { // Activate
		return
	}
	defer release(mgr)
	var enum uintptr
	if failed(vcall(mgr, 5, uintptr(unsafe.Pointer(&enum)))) || enum == 0 { // GetSessionEnumerator
		return
	}
	defer release(enum)
	var n int32
	vcall(enum, 3, uintptr(unsafe.Pointer(&n)))
	found := 0
	for i := int32(0); i < n; i++ {
		var ctl uintptr
		if failed(vcall(enum, 4, uintptr(i), uintptr(unsafe.Pointer(&ctl)))) || ctl == 0 {
			continue
		}
		var ctl2 uintptr
		if !failed(vcall(ctl, 0, uintptr(unsafe.Pointer(&iidSessionControl2)), uintptr(unsafe.Pointer(&ctl2)))) && ctl2 != 0 {
			var pid uint32
			vcall(ctl2, 14, uintptr(unsafe.Pointer(&pid)))
			if pid == gamePid {
				var vol uintptr
				if !failed(vcall(ctl, 0, uintptr(unsafe.Pointer(&iidSimpleAudioVolume)), uintptr(unsafe.Pointer(&vol)))) && vol != 0 {
					known := false
					for _, s := range d.sessions {
						if s.vol == vol {
							known = true
						}
					}
					if !known {
						var f float32
						vcall(vol, 4, uintptr(unsafe.Pointer(&f)))
						d.sessions = append(d.sessions, duckSession{vol: vol, orig: f})
						logf("Audio-Sitzung des Spiels gefunden, Lautstaerke %.2f", f)
					} else {
						release(vol)
					}
					found++
				}
			}
			release(ctl2)
		}
		release(ctl)
	}
}

func (d *ducker) apply() {
	for i := range d.sessions {
		s := &d.sessions[i]
		v := s.orig * d.factor
		vcall(s.vol, 3, uintptr(math.Float32bits(v)), 0) // SetMasterVolume
	}
}

// update is called every 20 ms
func (d *ducker) update(want bool) {
	if len(d.sessions) == 0 {
		if time.Since(d.lastScan) > 5*time.Second && (want || d.lastScan.IsZero()) {
			d.scan()
		}
		if len(d.sessions) == 0 {
			return
		}
	}
	if want && !d.ducked {
		// remember the current volume as the normal one
		for i := range d.sessions {
			var f float32
			if !failed(vcall(d.sessions[i].vol, 4, uintptr(unsafe.Pointer(&f)))) && d.factor >= 0.999 {
				d.sessions[i].orig = f
			}
		}
		d.ducked = true
	}
	target := float32(1)
	if want {
		target = d.level
	}
	if d.factor == target {
		if !want && d.ducked && d.factor >= 0.999 {
			d.ducked = false
		}
		return
	}
	if target < d.factor {
		d.factor -= 0.12 // about 70 ms down
		if d.factor < target {
			d.factor = target
		}
	} else {
		d.factor += 0.03 // about 300 ms up
		if d.factor > target {
			d.factor = target
		}
	}
	d.apply()
}

func (d *ducker) restore() {
	if d.factor < 1 {
		d.factor = 1
		d.apply()
	}
}
