package main

import (
	"os"
	"path/filepath"
	"runtime"
	"strconv"
	"strings"
	"unsafe"
)

var (
	clsidSpVoice       = mustGUID("96749377-3391-11D2-9EE3-00C04F797396")
	iidISpVoice        = mustGUID("6C44DF74-72B9-4992-A1EC-EF996E0422D4")
	clsidTokenCategory = mustGUID("A910187F-0C7A-45AC-92CC-59EDAFB77B53")
	iidTokenCategory   = mustGUID("2D3D3845-39AF-4850-BBF9-40B49780011D")
)

// ISpVoice vtable indices
const (
	vSetVoice  = 18
	vSpeak     = 20
	vGetStatus = 22
	vSetRate   = 28
	vSetVolume = 30
)

type voiceTok struct {
	name    string
	langs   []int
	token   uintptr
	oneCore bool
}

type sapi struct {
	voice    uintptr
	voices   []voiceTok
	lang     string
	wantDe   string
	wantEn   string
	current  string
	lastWarn string
}

func newSapi() *sapi {
	s := &sapi{lang: "de"}
	s.voice = coCreate(&clsidSpVoice, &iidISpVoice)
	if s.voice == 0 {
		logf("SAPI nicht verfuegbar")
		send("E nosapi")
		return nil
	}
	s.enumVoices(`HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Speech\Voices`, false)
	s.enumVoices(`HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Speech_OneCore\Voices`, true)
	logf("%d Stimmen gefunden", len(s.voices))
	if len(s.voices) == 0 {
		logf("ACHTUNG: 0 Stimmen gefunden")
	}
	s.writeVoiceList()
	s.setRate(2)
	return s
}

func dataKeyString(key uintptr, name string) string {
	var p uintptr
	var np uintptr
	var w *uint16
	if name != "" {
		w = wstr(name)
		np = uintptr(unsafe.Pointer(w))
	}
	hr := vcall(key, 6, np, uintptr(unsafe.Pointer(&p))) // ISpDataKey::GetStringValue
	runtime.KeepAlive(w)
	if failed(hr) || p == 0 {
		return ""
	}
	s := fromW(p)
	coFree(p)
	return s
}

func (s *sapi) enumVoices(cat string, oneCore bool) {
	c := coCreate(&clsidTokenCategory, &iidTokenCategory)
	if c == 0 {
		return
	}
	defer release(c)
	wcat := wstr(cat)
	hrSet := vcall(c, 15, uintptr(unsafe.Pointer(wcat)), 0)
	runtime.KeepAlive(wcat)
	if failed(hrSet) { // SetId
		logf("Kategorie nicht vorhanden: %s", cat)
		return
	}
	var enum uintptr
	if failed(vcall(c, 18, 0, 0, uintptr(unsafe.Pointer(&enum)))) || enum == 0 { // EnumTokens
		return
	}
	defer release(enum)
	var count uint32
	vcall(enum, 8, uintptr(unsafe.Pointer(&count))) // GetCount
	for i := uint32(0); i < count; i++ {
		var tok uintptr
		if failed(vcall(enum, 7, uintptr(i), uintptr(unsafe.Pointer(&tok)))) || tok == 0 { // Item
			continue
		}
		name := dataKeyString(tok, "")
		var attr uintptr
		langs := []int{}
		wattr := wstr("Attributes")
		hrOpen := vcall(tok, 9, uintptr(unsafe.Pointer(wattr)), uintptr(unsafe.Pointer(&attr)))
		runtime.KeepAlive(wattr)
		if !failed(hrOpen) && attr != 0 { // OpenKey
			l := dataKeyString(attr, "Language")
			for _, part := range strings.Split(l, ";") {
				v, err := strconv.ParseInt(strings.TrimSpace(part), 16, 32)
				if err == nil {
					langs = append(langs, int(v))
				}
			}
			if n := dataKeyString(attr, "Name"); name == "" {
				name = n
			}
			release(attr)
		}
		if name == "" {
			release(tok)
			continue
		}
		dup := false
		for _, v := range s.voices {
			if v.name == name {
				dup = true
			}
		}
		if dup {
			release(tok)
			continue
		}
		s.voices = append(s.voices, voiceTok{name: name, langs: langs, token: tok, oneCore: oneCore})
		logf("Stimme: %s Sprachen %v%s", name, langs, map[bool]string{true: " (OneCore)", false: ""}[oneCore])
	}
}

func (s *sapi) writeVoiceList() {
	var b strings.Builder
	b.WriteString("\xEF\xBB\xBF")
	for _, v := range s.voices {
		l := 0
		if len(v.langs) > 0 {
			l = v.langs[0]
		}
		b.WriteString(strconv.FormatInt(int64(l), 16))
		b.WriteString("\t")
		b.WriteString(v.name)
		b.WriteString("\r\n")
	}
	os.WriteFile(filepath.Join(modDir, "DDAccessVoices.txt"), []byte(b.String()), 0644)
}

func primaryMatch(langs []int, want int) bool {
	for _, l := range langs {
		if l&0x3FF == want&0x3FF {
			return true
		}
	}
	return false
}

func (s *sapi) applyVoice() {
	want := 0x407
	name := s.wantDe
	if s.lang == "en" {
		want = 0x409
		name = s.wantEn
	}
	var pick *voiceTok
	if name != "" {
		for i := range s.voices {
			if s.voices[i].name == name && primaryMatch(s.voices[i].langs, want) {
				pick = &s.voices[i]
			}
		}
	}
	try := func(v *voiceTok) bool {
		if v == nil {
			return false
		}
		if v.name == s.current {
			return true
		}
		hr := vcall(s.voice, vSetVoice, v.token)
		if failed(hr) {
			logf("SetVoice %s fehlgeschlagen %08x", v.name, uint32(hr))
			return false
		}
		s.current = v.name
		logf("Stimme gewaehlt: %s (%s)", v.name, s.lang)
		return true
	}
	if try(pick) {
		return
	}
	// first matching classic voice, then OneCore
	for pass := 0; pass < 2; pass++ {
		for i := range s.voices {
			v := &s.voices[i]
			if v.oneCore != (pass == 1) || !primaryMatch(v.langs, want) {
				continue
			}
			if try(v) {
				return
			}
		}
	}
	logf("Keine Stimme fuer Sprache %s", s.lang)
	if s.lastWarn != s.lang {
		s.lastWarn = s.lang
		send("E novoice %s", s.lang)
	}
}

func (s *sapi) speak(text string, interrupt bool) {
	flags := uintptr(1 | 0x10) // SPF_ASYNC | SPF_IS_NOT_XML
	if interrupt {
		flags |= 2 // SPF_PURGEBEFORESPEAK
	}
	w := wstr(text)
	vcall(s.voice, vSpeak, uintptr(unsafe.Pointer(w)), flags, 0)
	runtime.KeepAlive(w)
}

func (s *sapi) stop() {
	w := wstr("")
	vcall(s.voice, vSpeak, uintptr(unsafe.Pointer(w)), 1|2|0x10, 0)
	runtime.KeepAlive(w)
}

func (s *sapi) isSpeaking() bool {
	var st [16]uint32
	var bm uintptr
	hr := vcall(s.voice, vGetStatus, uintptr(unsafe.Pointer(&st[0])), uintptr(unsafe.Pointer(&bm)))
	if bm != 0 {
		coFree(bm)
	}
	if failed(hr) {
		return false
	}
	return st[3]&2 != 0 // dwRunningState & SPRS_IS_SPEAKING
}

func (s *sapi) setRate(r int) {
	if r < -10 {
		r = -10
	}
	if r > 10 {
		r = 10
	}
	vcall(s.voice, vSetRate, uintptr(int32(r)))
}

func (s *sapi) setVolume(v int) {
	if v < 0 {
		v = 0
	}
	if v > 100 {
		v = 100
	}
	vcall(s.voice, vSetVolume, uintptr(v))
}
