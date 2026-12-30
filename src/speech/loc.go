package main

import (
	"archive/zip"
	"encoding/binary"
	"io"
	"os"
	"path/filepath"
	"strings"
	"unicode/utf16"
)

// parseTable reads the game's text tables: u32 count, then (u32 keylen, key, u32 valuelen in UTF-16 units, value).
func parseTable(b []byte, out map[string]string) int {
	if len(b) < 4 {
		return 0
	}
	n := int(binary.LittleEndian.Uint32(b))
	o := 4
	got := 0
	for i := 0; i < n; i++ {
		if o+4 > len(b) {
			break
		}
		kl := int(binary.LittleEndian.Uint32(b[o:]))
		o += 4
		if kl < 0 || o+kl > len(b) {
			break
		}
		key := string(b[o : o+kl])
		o += kl
		if o+4 > len(b) {
			break
		}
		vl := int(binary.LittleEndian.Uint32(b[o:]))
		o += 4
		if vl < 0 || o+2*vl > len(b) {
			break
		}
		u := make([]uint16, vl)
		for j := 0; j < vl; j++ {
			u[j] = binary.LittleEndian.Uint16(b[o+2*j:])
		}
		o += 2 * vl
		val := string(utf16.Decode(u))
		val = strings.NewReplacer("\r", " ", "\n", " ", "\t", " ").Replace(val)
		out[key] = val
		got++
	}
	return got
}

func readZipEntries(zipPath string, match func(name string) bool, out map[string]string) int {
	zr, err := zip.OpenReader(zipPath)
	if err != nil {
		logf("Zip nicht lesbar: %s: %v", zipPath, err)
		return 0
	}
	defer zr.Close()
	total := 0
	for _, f := range zr.File {
		if !match(f.Name) {
			continue
		}
		rc, err := f.Open()
		if err != nil {
			continue
		}
		b, err := io.ReadAll(rc)
		rc.Close()
		if err != nil {
			continue
		}
		n := parseTable(b, out)
		logf("Texttabelle %s: %d", f.Name, n)
		total += n
	}
	return total
}

func extractLoc(sfx string) {
	sfx = strings.ToLower(sfx)
	if len(sfx) != 2 {
		send("Z %s fail", sfx)
		return
	}
	cacheDir := filepath.Join(modDir, "cache")
	os.MkdirAll(cacheDir, 0755)
	target := filepath.Join(cacheDir, "loc_"+sfx+".txt")
	zipDir := filepath.Join(gameDir, "data", "zip")
	m := map[string]string{}
	n := 0
	n += readZipEntries(filepath.Join(zipDir, "font.wad.zip"), func(name string) bool {
		return strings.EqualFold(name, "font/flash.bin."+sfx)
	}, m)
	n += readZipEntries(filepath.Join(zipDir, "design."+sfx+".zip"), func(name string) bool {
		return strings.HasPrefix(strings.ToLower(name), "localization/") && strings.HasSuffix(strings.ToLower(name), ".bin."+sfx)
	}, m)
	if n == 0 {
		logf("Keine Texte fuer %s", sfx)
		send("Z %s fail", sfx)
		return
	}
	var sb strings.Builder
	for k, v := range m {
		if strings.ContainsAny(k, "\t\n") {
			continue
		}
		sb.WriteString(k)
		sb.WriteString("\t")
		sb.WriteString(v)
		sb.WriteString("\n")
	}
	if err := os.WriteFile(target, []byte(sb.String()), 0644); err != nil {
		logf("Cache schreiben fehlgeschlagen: %v", err)
		send("Z %s fail", sfx)
		return
	}
	logf("Texte %s: %d Eintraege", sfx, len(m))
	send("Z %s ok", sfx)
}
