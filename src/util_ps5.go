//go:build ps5

package main

import "C"

import (
	"fmt"
	"io"
	"os"
	"runtime"
	"strings"
	"time"

	"github.com/veandco/go-sdl2/sdl"
)

func frameSleep(d time.Duration) {
	start := time.Now()
	time.Sleep(d)
	sdl.Waited(time.Since(start).Microseconds())
}

//export IkemenMain
func IkemenMain(baseDir, args *C.char) {
	if dir := C.GoString(baseDir); dir != "" {
		if err := os.Chdir(dir); err != nil {
			sdl.Message("Ikemen GO: " + err.Error())
		}
	}
	if runtime.GOOS == "freebsd" {
		if f, err := os.OpenFile("ps5-log.txt", os.O_WRONLY|os.O_APPEND|os.O_CREATE, 0644); err == nil {
			os.Stdout, os.Stderr = f, f
		}
	}
	os.Args = append([]string{"ikemen-go"}, strings.Fields(C.GoString(args))...)
	realMain()
}

func NewLogWriter() io.Writer { return os.Stderr }

func ShowInfoDialog(message, title string) {
	fmt.Fprintf(os.Stderr, "INFO [%s]: %s\n", title, message)
}

func ShowErrorDialog(message string) {
	fmt.Fprintf(os.Stderr, "I.K.E.M.E.N Error: %s\n", message)
	sdl.Message("Ikemen GO: " + message)
}

func LoadFntTtf(f *Fnt, fontfile string, filename string, height int32) {
	const spare = "font/Open_Sans/OpenSans-Regular.ttf"
	file := FileExist(SearchFile(filename, []string{fontfile, sys.motif.Def, "", "data/"}, "font/"))
	if file == "" {
		if file = FileExist(spare); file == "" {
			panic(fmt.Errorf("failed to find ttf font %v", filename))
		}
		fmt.Fprintf(os.Stderr, "Font %v not found, using %v\n", filename, file)
	}
	if height == -1 {
		height = int32(f.Size[1])
	} else {
		f.Size[1] = uint16(height)
	}
	ttf, err := gfxFont.LoadFont(file, height, int(sys.gameWidth), int(sys.gameHeight))
	if err != nil {
		panic(fmt.Errorf("failed to load ttf font %v: %w", file, err))
	}
	f.ttf = ttf.(Font)
	f.palettes = make([][256]uint32, 1)
}

const lateTextures = true

func selectRenderer(cfgVal string) (Renderer, FontRenderer) {
	const mark = "save/ps5-model-shaders.txt"
	if FileExist(mark) != "" {
		fmt.Fprintln(os.Stderr, "ps5: 3D models left out, they ended the app last time. Delete "+mark+" to try again")
		sys.cfg.Video.EnableModel, sys.cfg.Video.EnableModelShadow = false, false
	} else if sys.cfg.Video.EnableModel {
		if os.WriteFile(mark, []byte("The 3D model shaders are being compiled.\n"), 0644) == nil {
			sdl.FirstPicture = func() { os.Remove(mark) }
		}
	}
	return &Renderer_GL33{}, &FontRenderer_GL33{}
}

func Logcat(s string) { fmt.Println(s) }
