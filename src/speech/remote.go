package main

// Second speech server (64 bit, library Prism): OneCore voices or the running screen reader.
// This 32 bit server stays responsible for tones, ducking and SAPI and only hands the texts over.

import (
	"bufio"
	"encoding/base64"
	"fmt"
	"io"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"sync"
	"syscall"
	"time"
)

type remote struct {
	mode     string
	cmd      *exec.Cmd
	in       io.WriteCloser
	mu       sync.Mutex
	speaking bool
	sentAt   time.Time
	ready    bool
	failed   bool
	voices   []string
}

func startRemote(mode string) *remote {
	exe, _ := os.Executable()
	p := filepath.Join(filepath.Dir(exe), "DDAccessSpeech64.exe")
	c := exec.Command(p, mode, modDir)
	c.SysProcAttr = &syscall.SysProcAttr{HideWindow: true, CreationFlags: 0x08000000}
	in, err := c.StdinPipe()
	if err != nil {
		return nil
	}
	out, err := c.StdoutPipe()
	if err != nil {
		return nil
	}
	if err := c.Start(); err != nil {
		logf("DDAccessSpeech64 startet nicht: %v", err)
		return nil
	}
	r := &remote{mode: mode, cmd: c, in: in, sentAt: time.Now()}
	logf("DDAccessSpeech64 gestartet (%s), PID %d", mode, c.Process.Pid)
	go func() {
		sc := bufio.NewScanner(out)
		for sc.Scan() {
			l := strings.TrimRight(sc.Text(), "\r")
			r.mu.Lock()
			switch {
			case l == "D1":
				r.speaking = true
			case l == "D0":
				r.speaking = false
			case strings.HasPrefix(l, "V "):
				r.voices = append(r.voices, l[2:])
			case strings.HasPrefix(l, "R "):
				r.ready = true
				if mode == "onecore" && !r.failed {
					writeRemoteVoices(r.voices)
				}
			case strings.HasPrefix(l, "M none"):
				r.failed = true
			case strings.HasPrefix(l, "M "):
				send("G %s", l[2:])
			case strings.HasPrefix(l, "E "):
				logf("Speech64: %s", l)
				if strings.Contains(l, "kein Screenreader") {
					send("E noreader")
				}
			}
			r.mu.Unlock()
		}
		r.mu.Lock()
		r.failed = true
		r.mu.Unlock()
		logf("DDAccessSpeech64 beendet")
	}()
	return r
}

func writeRemoteVoices(v []string) {
	var b strings.Builder
	for _, l := range v {
		p := strings.SplitN(l, "|", 2)
		code := "0"
		if p[0] == "de" {
			code = "407"
		} else if p[0] == "en" {
			code = "409"
		}
		b.WriteString(code + "\t" + p[1] + "\r\n")
	}
	os.WriteFile(filepath.Join(modDir, "DDAccessVoicesOneCore.txt"), []byte(b.String()), 0644)
}

func (r *remote) line(f string, a ...interface{}) { fmt.Fprintf(r.in, f+"\n", a...) }
func enc(s string) string {
	if s == "" {
		return "-"
	}
	return base64.StdEncoding.EncodeToString([]byte(s))
}
func (r *remote) speak(text, lang string, interrupt bool) {
	k := "q"
	if interrupt {
		k = "i"
	}
	r.mu.Lock()
	r.sentAt = time.Now()
	r.mu.Unlock()
	r.line("S %s %s %s", k, lang, enc(text))
}
func (r *remote) isSpeaking() bool {
	r.mu.Lock()
	defer r.mu.Unlock()
	return r.speaking || time.Since(r.sentAt) < 150*time.Millisecond
}
func (r *remote) isFailed() bool {
	r.mu.Lock()
	defer r.mu.Unlock()
	return r.failed
}
func (r *remote) quit() {
	r.line("Q")
	r.in.Close()
	c := r.cmd
	go func() {
		t := time.AfterFunc(time.Second, func() { c.Process.Kill() })
		c.Wait()
		t.Stop()
	}()
}
