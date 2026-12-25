package syscall

import "sync"

var ps5Folder = struct {
	sync.RWMutex
	name string
}{name: "/app0"}

func ps5FullPath(path string) string {
	if path == "" || path[0] == '/' {
		return path
	}
	ps5Folder.RLock()
	defer ps5Folder.RUnlock()
	return ps5CleanPath(ps5Folder.name + "/" + path)
}

func ps5PathPtr(path string) (*byte, error) { return BytePtrFromString(ps5FullPath(path)) }

func ps5CleanPath(path string) string {
	out := make([]byte, 0, len(path)+1)
	for i := 0; i < len(path); {
		for i < len(path) && path[i] == '/' {
			i++
		}
		j := i
		for j < len(path) && path[j] != '/' {
			j++
		}
		switch part := path[i:j]; part {
		case "", ".":
		case "..":
			for len(out) > 0 {
				c := out[len(out)-1]
				out = out[:len(out)-1]
				if c == '/' {
					break
				}
			}
		default:
			out = append(append(out, '/'), part...)
		}
		i = j
	}
	if len(out) == 0 || path[len(path)-1] == '/' {
		out = append(out, '/')
	}
	return string(out)
}

func ps5Chdir(path string) error {
	if path == "" {
		return ENOENT
	}
	path = ps5FullPath(path)
	var st Stat_t
	if err := Stat(path, &st); err != nil {
		return err
	}
	if st.Mode&S_IFMT != S_IFDIR {
		return ENOTDIR
	}
	if path = ps5CleanPath(path); len(path) > 1 && path[len(path)-1] == '/' {
		path = path[:len(path)-1]
	}
	ps5Folder.Lock()
	ps5Folder.name = path
	ps5Folder.Unlock()
	return nil
}

func ps5Getwd() (string, error) {
	ps5Folder.RLock()
	defer ps5Folder.RUnlock()
	return ps5Folder.name, nil
}
