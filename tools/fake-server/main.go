package main

import (
	"crypto/sha256"
	"crypto/subtle"
	"encoding/hex"
	"encoding/json"
	"flag"
	"fmt"
	"log"
	"net/http"
	"sync"
	"time"
)

const (
	stateIdle         = "idle"
	statePlateReady   = "plate_ready"
	stateClearPending = "clear_pending"

	actionClearBed    = "clear_bed"
	actionCancelClear = "cancel_clear"

	clearDelay   = 15 * time.Second
	pollMs       = 2000
	countdownMs  = 1000
	clearHoldMs  = 1000
	firstBedRev  = 41
	maxPressBody = 1024
	etagLength   = 8
)

type led struct {
	Color   string `json:"color"`
	Pattern string `json:"pattern"`
}

type press struct {
	Action string `json:"action"`
	BedRev int64  `json:"bed_rev"`
	HoldMs int    `json:"hold_ms"`
}

type state struct {
	V        int       `json:"v"`
	ETag     string    `json:"etag"`
	State    string    `json:"state"`
	LED      led       `json:"led"`
	Lines    [2]string `json:"lines"`
	Press    *press    `json:"press,omitempty"`
	Identify bool      `json:"identify"`
	PollMs   int       `json:"poll_ms"`
}

var screens = map[string]state{
	"unbound":         {LED: led{"8000ff", "solid"}, Lines: [2]string{"No printer", "b7k2q9"}},
	"offline":         {LED: led{"ff0000", "slow"}, Lines: [2]string{"P1S 2", "Offline"}},
	stateIdle:         {LED: led{"000000", "off"}, Lines: [2]string{"P1S 2", "Idle"}},
	"printing":        {LED: led{"0000ff", "solid"}, Lines: [2]string{"2/5 Rover arm with long bracket", "45%  1h12m"}},
	"paused":          {LED: led{"ffff00", "solid"}, Lines: [2]string{"Rover arm", "Paused"}},
	"needs_person":    {LED: led{"ff0000", "fast"}, Lines: [2]string{"Rover arm", "Filament out"}},
	"check":           {LED: led{"ff0000", "fast"}, Lines: [2]string{"P1S 2", "Check - Orion"}},
	"maintenance":     {LED: led{"ffffff", "solid"}, Lines: [2]string{"P1S 2", "Maintenance"}},
	statePlateReady:   {LED: led{"00ff00", "pulse"}, Lines: [2]string{"Bracket v3 x4", "Done - hold"}},
	stateClearPending: {LED: led{"00ff00", "fast"}, Lines: [2]string{"Rover arm", ""}},
}

type farm struct {
	mu       sync.Mutex
	token    string
	name     string
	bedRev   int64
	clearAt  time.Time
	identify bool
}

func (f *farm) change(name string) {
	f.name = name
	f.bedRev++
	f.clearAt = time.Now().Add(clearDelay)
}

func (f *farm) current() state {
	if f.name == stateClearPending && time.Now().After(f.clearAt) {
		f.change(stateIdle)
	}
	s := screens[f.name]
	s.V = 1
	s.State = f.name
	s.Identify = f.identify
	s.PollMs = pollMs
	switch f.name {
	case statePlateReady:
		s.Press = &press{actionClearBed, f.bedRev, clearHoldMs}
	case stateClearPending:
		s.Press = &press{actionCancelClear, f.bedRev, 0}
		s.PollMs = countdownMs
		s.Lines[1] = fmt.Sprintf("Start in %ds", int(time.Until(f.clearAt).Seconds()))
	}
	body, _ := json.Marshal(s)
	hash := sha256.Sum256(body)
	s.ETag = hex.EncodeToString(hash[:])[:etagLength]
	return s
}

func (f *farm) authorized(next http.HandlerFunc) http.HandlerFunc {
	want := []byte("Bearer " + f.token)
	return func(w http.ResponseWriter, r *http.Request) {
		if subtle.ConstantTimeCompare([]byte(r.Header.Get("Authorization")), want) != 1 {
			w.WriteHeader(http.StatusUnauthorized)
			return
		}
		f.mu.Lock()
		defer f.mu.Unlock()
		next(w, r)
	}
}

func reply(w http.ResponseWriter, status int, s state) {
	w.Header().Set("Content-Type", "application/json")
	w.Header().Set("ETag", s.ETag)
	w.WriteHeader(status)
	_ = json.NewEncoder(w).Encode(s)
}

func (f *farm) getState(w http.ResponseWriter, r *http.Request) {
	s := f.current()
	if r.Header.Get("If-None-Match") == s.ETag {
		w.WriteHeader(http.StatusNotModified)
		return
	}
	reply(w, http.StatusOK, s)
}

func (f *farm) postPress(w http.ResponseWriter, r *http.Request) {
	var got press
	if err := json.NewDecoder(http.MaxBytesReader(w, r.Body, maxPressBody)).Decode(&got); err != nil {
		w.WriteHeader(http.StatusBadRequest)
		return
	}
	s := f.current()
	if s.Press == nil || *s.Press != got {
		log.Printf("press %+v is stale", got)
		reply(w, http.StatusConflict, s)
		return
	}
	log.Printf("press %+v", got)
	if got.Action == actionClearBed {
		f.change(stateClearPending)
	} else {
		f.change(statePlateReady)
	}
	reply(w, http.StatusOK, f.current())
}

func (f *farm) setState(w http.ResponseWriter, r *http.Request) {
	name := r.PathValue("state")
	if _, ok := screens[name]; !ok {
		w.WriteHeader(http.StatusNotFound)
		return
	}
	f.change(name)
	reply(w, http.StatusOK, f.current())
}

func (f *farm) toggleIdentify(w http.ResponseWriter, _ *http.Request) {
	f.identify = !f.identify
	reply(w, http.StatusOK, f.current())
}

func main() {
	listen := flag.String("listen", "127.0.0.1:8099", "address")
	token := flag.String("token", "test-token", "button token")
	flag.Parse()

	f := &farm{token: *token, name: statePlateReady, bedRev: firstBedRev}
	mux := http.NewServeMux()
	mux.HandleFunc("GET /button/v1/state", f.authorized(f.getState))
	mux.HandleFunc("POST /button/v1/press", f.authorized(f.postPress))
	mux.HandleFunc("POST /fake/state/{state}", f.authorized(f.setState))
	mux.HandleFunc("POST /fake/identify", f.authorized(f.toggleIdentify))
	log.Printf("listen on http://%s", *listen)
	log.Fatal(http.ListenAndServe(*listen, mux))
}
