// DDAccessSpeech: speech server for DDAccess.
// SAPI 5 voices (by language), tone mixer (waveOut), ducking of the game's audio session (Core Audio),
// extraction of the game's text tables for the mod. Commands arrive line by line on stdin.
package main

import (
	"bufio"
	"encoding/base64"
	"fmt"
	"os"
	"path/filepath"
	"runtime"
	"strconv"
	"strings"
	"sync"
	"time"
)

var (
	modDir  string
	gameDir string
	gamePid uint32
	logF    *os.File
	logMu   sync.Mutex
	outMu   sync.Mutex
)

func logf(f string, a ...interface{}) {
	logMu.Lock()
	defer logMu.Unlock()
	if logF != nil {
		fmt.Fprintf(logF, "[%s] %s\r\n", time.Now().Format("15:04:05.000"), fmt.Sprintf(f, a...))
	}
}

func send(f string, a ...interface{}) {
	outMu.Lock()
	defer outMu.Unlock()
	fmt.Fprintf(os.Stdout, f+"\n", a...)
}

type cmd struct {
	kind string
	args []string
	text string
}

func main() {
	runtime.GOMAXPROCS(2)
	if len(os.Args) >= 3 {
		modDir = filepath.Clean(os.Args[1])
		gameDir = filepath.Clean(os.Args[2])
	}
	if len(os.Args) >= 4 {
		v, _ := strconv.ParseUint(os.Args[3], 10, 32)
		gamePid = uint32(v)
	}
	if modDir == "" {
		modDir = "."
	}
	os.Rename(filepath.Join(modDir, "DDAccessSpeech.log"), filepath.Join(modDir, "DDAccessSpeech_vorher.log"))
	logF, _ = os.Create(filepath.Join(modDir, "DDAccessSpeech.log"))
	logf("DDAccessSpeech gestartet. Mod: %s Spiel: %s PID %d", modDir, gameDir, gamePid)

	startMixer()
	speechCh := make(chan cmd, 256)
	go speechLoop(speechCh)

	sc := bufio.NewScanner(os.Stdin)
	sc.Buffer(make([]byte, 1<<20), 1<<20)
	for sc.Scan() {
		line := strings.TrimRight(sc.Text(), "\r")
		if line == "" {
			continue
		}
		parts := strings.Fields(line)
		switch parts[0] {
		case "S":
			if len(parts) >= 3 {
				b, err := base64.StdEncoding.DecodeString(parts[2])
				if err == nil {
					speechCh <- cmd{kind: "S", args: []string{parts[1]}, text: string(b)}
				}
			}
		case "X":
			speechCh <- cmd{kind: "X"}
		case "C":
			if len(parts) >= 3 {
				speechCh <- cmd{kind: "C", args: parts[1:]}
			}
		case "B":
			playToneCmd(parts[1:])
		case "Z":
			if len(parts) >= 2 {
				go extractLoc(parts[1])
			}
		case "L":
			if len(parts) >= 2 {
				b, _ := base64.StdEncoding.DecodeString(parts[1])
				logf("DLL: %s", string(b))
			}
		case "Q":
			speechCh <- cmd{kind: "Q"}
			time.Sleep(300 * time.Millisecond)
			os.Exit(0)
		}
	}
	// stdin closed: game ended
	logf("Eingabe geschlossen, beende.")
	speechCh <- cmd{kind: "Q"}
	time.Sleep(400 * time.Millisecond)
	os.Exit(0)
}

// ------------------------------------------------------------------ speech loop
type config struct {
	engine       int // 0 SAPI, 1 OneCore, 2 screen reader (both by Prism)
	rate, volume int
	lang         string
	ocDe, ocEn   string
}

var modes = []string{"sapi", "onecore", "reader"}

func speechLoop(ch chan cmd) {
	runtime.LockOSThread()
	coInit()
	v := newSapi()
	d := newDucker()
	cfg := config{volume: 100, lang: "de"}
	var r *remote
	if v != nil {
		send("R %d", len(v.voices))
	} else {
		send("R 0")
	}
	configure := func() {
		if r == nil {
			return
		}
		r.line("C rate %d", cfg.rate)
		r.line("C volume %d", cfg.volume)
		r.line("C voice de %s", enc(cfg.ocDe))
		r.line("C voice en %s", enc(cfg.ocEn))
	}
	var pending []cmd // spoken while the 64 bit server did not work
	speak := func(text string, interrupt bool) {
		if r != nil && !r.isFailed() {
			if !r.ready {
				pending = append(pending, cmd{text: text})
			}
			r.speak(text, cfg.lang, interrupt)
		} else if v != nil {
			v.speak(text, interrupt)
		}
	}
	tick := time.NewTicker(20 * time.Millisecond)
	speaking := false
	lastEnd := time.Now()
	for {
		select {
		case c := <-ch:
			switch c.kind {
			case "S":
				logf("Sprich %s: %s", c.args[0], c.text)
				speak(c.text, c.args[0] == "i")
			case "X":
				if v != nil {
					v.stop()
				}
				if r != nil {
					r.line("X")
				}
			case "C":
				key, val := c.args[0], ""
				if len(c.args) > 1 {
					val = c.args[1]
				}
				n, _ := strconv.Atoi(val)
				switch key {
				case "engine":
					if n < 0 || n > 2 || n == cfg.engine {
						break
					}
					cfg.engine = n
					if r != nil {
						r.quit()
						r = nil
					}
					if v != nil {
						v.stop()
					}
					pending = nil
					if n > 0 {
						r = startRemote(modes[n])
						if r == nil {
							send("E fallback")
						}
					} else {
						send("G sapi SAPI")
					}
					configure()
				case "ocde", "ocen":
					name := ""
					if val != "-" {
						if b, err := base64.StdEncoding.DecodeString(val); err == nil {
							name = string(b)
						}
					}
					if key == "ocde" && name != cfg.ocDe {
						cfg.ocDe = name
						configure()
					} else if key == "ocen" && name != cfg.ocEn {
						cfg.ocEn = name
						configure()
					}
				default:
					applySetting(v, d, key, val)
					if key == "rate" && n != cfg.rate {
						cfg.rate = n
						configure()
					}
					if key == "volume" && n != cfg.volume {
						cfg.volume = n
						configure()
					}
					if key == "lang" {
						cfg.lang = val
					}
				}
			case "Q":
				if r != nil {
					r.quit()
				}
				if d != nil {
					d.restore()
				}
				return
			}
		case <-tick.C:
			now := false
			if r != nil {
				if r.isFailed() {
					r.quit()
					r = nil
					send("E fallback")
					for i, p := range pending {
						if v != nil {
							v.speak(p.text, i == 0)
						}
					}
					pending = nil
				} else {
					if r.ready {
						pending = nil
					}
					now = r.isSpeaking()
				}
			}
			if v != nil && v.isSpeaking() {
				now = true
			}
			if now != speaking {
				speaking = now
				if now {
					send("D1")
				} else {
					send("D0")
					lastEnd = time.Now()
				}
			}
			if d != nil {
				want := (speaking && d.onSpeech) || (d.onTones && tonesActive())
				hold := time.Since(lastEnd) < 350*time.Millisecond
				d.update(want || hold && d.isDucked() && d.onSpeech)
			}
		}
	}
}

func applySetting(v *sapi, d *ducker, key, val string) {
	n, _ := strconv.Atoi(val)
	switch key {
	case "rate":
		if v != nil {
			v.setRate(n)
		}
	case "volume":
		if v != nil {
			v.setVolume(n)
		}
	case "tonevol":
		// tone volume is applied by the DLL per tone
	case "duck":
		if d != nil {
			d.onSpeech = n != 0
		}
	case "ducktones":
		if d != nil {
			d.onTones = n != 0
		}
	case "ducklevel":
		if d != nil && n >= 10 && n <= 100 {
			d.level = float32(n) / 100
		}
	case "voicede", "voiceen":
		name := ""
		if val != "-" {
			b, err := base64.StdEncoding.DecodeString(val)
			if err == nil {
				name = string(b)
			}
		}
		if v != nil {
			if key == "voicede" {
				v.wantDe = name
			} else {
				v.wantEn = name
			}
			v.applyVoice()
		}
	case "lang":
		if v != nil {
			v.lang = val
			v.applyVoice()
		}
	}
}
