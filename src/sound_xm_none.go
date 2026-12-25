//go:build ps5

package main

import (
	"io"

	"github.com/gopxl/beep/v2"
)

func xmpDecode(f io.ReadSeekCloser) (beep.StreamSeekCloser, beep.Format, error) {
	return nil, beep.Format{}, Error("module music (xm, mod, it, s3m) is not supported in this build")
}
