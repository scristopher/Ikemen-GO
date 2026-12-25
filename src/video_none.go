//go:build novideo || ps5

package main

type bgVideo struct {
	texture Texture
	muted   bool
}

func (bgv *bgVideo) Open(filename string, volume int, sm BgVideoScaleMode, sf BgVideoScaleFilter, loop bool) error {
	sys.appendToConsole("Videos are not supported in this build: " + filename)
	return nil
}
func (bgv *bgVideo) Tick() error        { return nil }
func (bgv *bgVideo) SetPlaying(on bool) {}
func (bgv *bgVideo) SetVisible(on bool) {}
func (bgv *bgVideo) Reset()             {}
func (bgv *bgVideo) updateAudioVolume() {}
func (bgv *bgVideo) MixerCleared()      {}
func (bgv *bgVideo) Close()             {}
