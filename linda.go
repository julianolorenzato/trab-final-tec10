package main

import (
	"bufio"
	"fmt"
	"net"
	"os"
	"strconv"
	"strings"
	"sync"
)

type TupleSpace struct {
	mu    sync.Mutex
	cond  *sync.Cond
	space map[string][]string
}

func NewTupleSpace() *TupleSpace {
	ts := &TupleSpace{
		space: make(map[string][]string),
	}
	ts.cond = sync.NewCond(&ts.mu)
	return ts
}

func (ts *TupleSpace) WR(k, v string) {
	ts.mu.Lock()
	ts.space[k] = append(ts.space[k], v)
	ts.cond.Broadcast()
	ts.mu.Unlock()
}

func (ts *TupleSpace) RD(k string) string {
	ts.mu.Lock()
	defer ts.mu.Unlock()

	for {
		if q, ok := ts.space[k]; ok && len(q) > 0 {
			return q[0]
		}
		ts.cond.Wait()
	}
}

func (ts *TupleSpace) IN(k string) string {
	ts.mu.Lock()
	defer ts.mu.Unlock()

	for {
		if q, ok := ts.space[k]; ok && len(q) > 0 {
			v := q[0]
			ts.space[k] = q[1:]
			if len(ts.space[k]) == 0 {
				delete(ts.space, k)
			}
			return v
		}
		ts.cond.Wait()
	}
}

func service(id int, v string) (string, bool) {
	switch id {
	case 1:
		return strings.ToUpper(v), true
	case 2:
		r := []rune(v)
		for i, j := 0, len(r)-1; i < j; i, j = i+1, j-1 {
			r[i], r[j] = r[j], r[i]
		}
		return string(r), true
	case 3:
		return strconv.Itoa(len(v)), true
	default:
		return "", false
	}
}

func (ts *TupleSpace) EX(kin, kout string, svc int) bool {
	ts.mu.Lock()
	defer ts.mu.Unlock()

	for {
		if q, ok := ts.space[kin]; ok && len(q) > 0 {
			v := q[0]
			ts.space[kin] = q[1:]
			if len(ts.space[kin]) == 0 {
				delete(ts.space, kin)
			}

			if vout, ok := service(svc, v); ok {
				ts.space[kout] = append(ts.space[kout], vout)
				ts.cond.Broadcast()
				return true
			}
			return false
		}
		ts.cond.Wait()
	}
}

func handle(conn net.Conn, ts *TupleSpace) {
	defer conn.Close()
	sc := bufio.NewScanner(conn)

	for sc.Scan() {
		cmd := strings.Fields(sc.Text())
		if len(cmd) == 0 {
			fmt.Fprintln(conn, "ERROR")
			continue
		}

		switch cmd[0] {
		case "WR":
			ts.WR(cmd[1], cmd[2])
			fmt.Fprintln(conn, "OK")

		case "RD":
			v := ts.RD(cmd[1])
			fmt.Fprintf(conn, "OK %s\n", v)

		case "IN":
			v := ts.IN(cmd[1])
			fmt.Fprintf(conn, "OK %s\n", v)

		case "EX":
			svc, _ := strconv.Atoi(cmd[3])
			if ts.EX(cmd[1], cmd[2], svc) {
				fmt.Fprintln(conn, "OK")
			} else {
				fmt.Fprintln(conn, "NO-SERVICE")
			}

		default:
			fmt.Fprintln(conn, "ERROR")
		}
	}
}

func main() {
	port := "54321"
	if len(os.Args) > 1 {
		port = os.Args[1]
	}

	ts := NewTupleSpace()
	ln, err := net.Listen("tcp", ":"+port)
	if err != nil {
		panic(err)
	}
	fmt.Println("Linda Go listening on", port)

	for {
		conn, _ := ln.Accept()
		go handle(conn, ts)
	}
}
