package sdl

/*
#cgo freebsd CFLAGS: -I${SRCDIR}/../../boilerplate/include -O2 -Wall
#cgo freebsd pkg-config: egl
#include <stdlib.h>
#include "platform.h"
*/
import "C"

import (
	"errors"
	"time"
	"unsafe"
)

func lastError() error { return errors.New(C.GoString(C.plat_error())) }

func Init(flags uint32) error {
	if C.plat_init() == 0 {
		return lastError()
	}
	return nil
}
func InitSubSystem(flags uint32) error    { return nil }
func Quit()                               { C.plat_quit() }
func SetHint(name, value string) bool     { return true }
func ShowCursor(toggle int) (int, error)  { return 0, nil }
func GetClipboardText() (string, error)   { return "", nil }
func GameControllerAddMapping(string) int { return 0 }
func GetPerformanceCounter() uint64       { return uint64(time.Since(start)) + 1 }
func GetPerformanceFrequency() uint64     { return uint64(time.Second) }

var start = time.Now()

func Message(text string) {
	c := C.CString(text)
	C.plat_message(c)
	C.free(unsafe.Pointer(c))
}

func Waited(us int64) { C.plat_waited(C.longlong(us)) }

var FirstPicture func()

type (
	WindowFlags uint32
	GLattr      uint32
	GLContext   unsafe.Pointer
	DisplayMode struct {
		Format      uint32
		W, H        int32
		RefreshRate int32
	}
	Window  struct{ w, h int32 }
	Surface struct{ pixels []byte }
)

func GetDesktopDisplayMode(display int) (DisplayMode, error) {
	var w, h C.int
	C.plat_size(&w, &h)
	return DisplayMode{W: int32(w), H: int32(h), RefreshRate: 60}, nil
}

func CreateWindow(title string, x, y, w, h int32, flags WindowFlags) (*Window, error) {
	return &Window{w, h}, nil
}
func (w *Window) GLCreateContext() (GLContext, error) {
	if C.plat_gl_open(C.int(w.w), C.int(w.h)) == 0 {
		return nil, lastError()
	}
	return GLContext(unsafe.Pointer(w)), nil
}
func (w *Window) GLMakeCurrent(GLContext) error { return nil }
func (w *Window) GLSwap() {
	C.plat_gl_swap()
	if FirstPicture != nil {
		FirstPicture()
		FirstPicture = nil
	}
}

func (w *Window) GetSize() (int32, int32)         { m, _ := GetDesktopDisplayMode(0); return m.W, m.H }
func (w *Window) SetSize(width, height int32)     {}
func (w *Window) GetPosition() (int32, int32)     { return 0, 0 }
func (w *Window) SetPosition(x, y int32)          {}
func (w *Window) SetResizable(bool)               {}
func (w *Window) SetBordered(bool)                {}
func (w *Window) SetFullscreen(uint32) error      { return nil }
func (w *Window) SetIcon(*Surface)                {}
func (w *Window) GetDisplayIndex() (int, error)   { return 0, nil }
func (w *Window) Destroy() error                  { C.plat_gl_close(); return nil }
func GLSetAttribute(attr GLattr, value int) error { return nil }
func GLSetSwapInterval(interval int) error        { C.plat_gl_interval(C.int(interval)); return nil }

func CreateRGBSurfaceWithFormat(flags uint32, w, h, depth int32, format uint32) (*Surface, error) {
	return &Surface{make([]byte, w*h*4)}, nil
}
func (s *Surface) Lock() error    { return nil }
func (s *Surface) Unlock()        {}
func (s *Surface) Free()          {}
func (s *Surface) Pixels() []byte { return s.pixels }

type (
	AudioDeviceID uint32
	AudioSpec     struct {
		Freq     int32
		Format   uint16
		Channels uint8
		Silence  uint8
		Samples  uint16
	}
)

func OpenAudioDevice(name string, capture bool, wanted, got *AudioSpec, changes int) (AudioDeviceID, error) {
	if C.plat_audio_open(C.int(wanted.Freq)) == 0 {
		return 0, lastError()
	}
	return 1, nil
}
func ClearQueuedAudio(AudioDeviceID) {}
func PauseAudioDevice(_ AudioDeviceID, on bool) {
	p := C.int(0)
	if on {
		p = 1
	}
	C.plat_audio_pause(p)
}
func GetQueuedAudioSize(AudioDeviceID) uint32 { return uint32(C.plat_audio_queued()) }
func QueueAudio(_ AudioDeviceID, b []byte) error {
	if len(b) > 0 {
		C.plat_audio_queue(unsafe.Pointer(&b[0]), C.int(len(b)))
	}
	return nil
}
func CloseAudioDevice(AudioDeviceID) { C.plat_audio_close() }

type (
	Keycode              int32
	Keymod               uint16
	JoystickID           int32
	GameControllerButton uint8
	GameControllerAxis   uint8
	Event                interface{}
	Keysym               struct {
		Sym Keycode
		Mod Keymod
	}
	QuitEvent     struct{}
	KeyboardEvent struct {
		State  uint8
		Keysym Keysym
	}
	WindowEvent         struct{ Event uint8 }
	TextInputEvent      struct{ Text string }
	ControllerAxisEvent struct {
		Which JoystickID
		Axis  GameControllerAxis
		Value int16
	}
	ControllerButtonEvent struct {
		Which  JoystickID
		Button GameControllerButton
		State  uint8
	}
	JoyDeviceAddedEvent   struct{ Which JoystickID }
	JoyDeviceRemovedEvent struct{ Which JoystickID }
)

type GameController struct{ index int }
type Joystick struct{ index int }

type padState struct {
	here    bool
	buttons uint32
	axes    [6]int16
}

var (
	pads   [C.PLAT_PADS]padState
	queue  []Event
	asleep bool
)

func readPads() {
	for i := range pads {
		var now padState
		var b C.uint32_t
		var a [6]C.int16_t
		now.here = C.plat_pad(C.int(i), &b, &a[0]) != 0
		if now.here {
			now.buttons = uint32(b)
			for n := range a {
				now.axes[n] = int16(a[n])
			}
		}
		old, id := pads[i], JoystickID(i)
		pads[i] = now
		if now.here && !old.here {
			queue = append(queue, JoyDeviceAddedEvent{id})
		}
		for n := 0; n < 15; n++ {
			if (now.buttons^old.buttons)>>n&1 != 0 {
				queue = append(queue, ControllerButtonEvent{id, GameControllerButton(n), uint8(now.buttons >> n & 1)})
			}
		}
		for n := range now.axes {
			if now.axes[n] != old.axes[n] {
				queue = append(queue, ControllerAxisEvent{id, GameControllerAxis(n), now.axes[n]})
			}
		}
		if old.here && !now.here {
			queue = append(queue, JoyDeviceRemovedEvent{id})
		}
	}
}

func PollEvent() Event {
	if len(queue) == 0 {
		if asleep = !asleep; !asleep {
			return nil
		}
		if readPads(); len(queue) == 0 {
			asleep = false
			return nil
		}
	}
	e := queue[0]
	queue = queue[1:]
	return e
}

func GameControllerOpen(index int) *GameController {
	if index < 0 || index >= len(pads) {
		return nil
	}
	return &GameController{index}
}
func (c *GameController) Attached() bool      { return pads[c.index].here }
func (c *GameController) Name() string        { return "DualSense Wireless Controller" }
func (c *GameController) Path() string        { return "" }
func (c *GameController) Vendor() int         { return 0x054c }
func (c *GameController) Product() int        { return 0x0ce6 }
func (c *GameController) ProductVersion() int { return 0x0100 }
func (c *GameController) HasRumble() bool     { return true }
func (c *GameController) Close()              { C.plat_rumble(C.int(c.index), 0, 0) }
func (c *GameController) Joystick() *Joystick { return &Joystick{c.index} }
func (j *Joystick) InstanceID() JoystickID    { return JoystickID(j.index) }
func (c *GameController) Rumble(low, high uint16, ms uint32) error {
	rumble(c.index, low, high, ms)
	return nil
}

var rumbleTimer [C.PLAT_PADS]*time.Timer

func rumble(index int, low, high uint16, ms uint32) {
	if t := rumbleTimer[index]; t != nil {
		t.Stop()
	}
	C.plat_rumble(C.int(index), C.int(low>>8), C.int(high>>8))
	if low|high != 0 {
		rumbleTimer[index] = time.AfterFunc(time.Duration(ms)*time.Millisecond, func() { C.plat_rumble(C.int(index), 0, 0) })
	}
}
