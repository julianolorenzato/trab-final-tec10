use std::{
    collections::{HashMap, VecDeque},
    io::{BufRead, BufReader, Write},
    net::{TcpListener, TcpStream},
    sync::{Arc, Condvar, Mutex},
    thread,
};

type Space = HashMap<String, VecDeque<String>>;

struct TupleSpace {
    space: Mutex<Space>,
    cond: Condvar,
}

impl TupleSpace {
    fn new() -> Self {
        Self {
            space: Mutex::new(HashMap::new()),
            cond: Condvar::new(),
        }
    }

    fn wr(&self, k: &str, v: String) {
        let mut s = self.space.lock().unwrap();
        s.entry(k.to_string()).or_default().push_back(v);
        self.cond.notify_all();
    }

    fn rd(&self, k: &str) -> String {
        let mut s = self.space.lock().unwrap();
        loop {
            if let Some(q) = s.get(k) {
                if let Some(v) = q.front() {
                    return v.clone();
                }
            }
            s = self.cond.wait(s).unwrap();
        }
    }

    fn inn(&self, k: &str) -> String {
        let mut s = self.space.lock().unwrap();
        loop {
            if let Some(q) = s.get_mut(k) {
                if let Some(v) = q.pop_front() {
                    if q.is_empty() {
                        s.remove(k);
                    }
                    return v;
                }
            }
            s = self.cond.wait(s).unwrap();
        }
    }

    fn ex(&self, kin: &str, kout: &str, svc: u32) -> bool {
        let mut s = self.space.lock().unwrap();
        loop {
            if let Some(q) = s.get_mut(kin) {
                if let Some(v) = q.pop_front() {
                    if q.is_empty() {
                        s.remove(kin);
                    }

                    if let Some(vout) = service(svc, &v) {
                        s.entry(kout.to_string()).or_default().push_back(vout);
                        self.cond.notify_all();
                        return true;
                    }
                    return false;
                }
            }
            s = self.cond.wait(s).unwrap();
        }
    }
}

fn service(id: u32, v: &str) -> Option<String> {
    match id {
        1 => Some(v.to_uppercase()),
        2 => Some(v.chars().rev().collect()),
        3 => Some(v.len().to_string()),
        _ => None,
    }
}

fn handle(stream: TcpStream, ts: Arc<TupleSpace>) {
    let reader = BufReader::new(stream.try_clone().unwrap());
    let mut writer = stream;

    for line in reader.lines() {
        let cmd = line.unwrap();
        let parts: Vec<_> = cmd.split_whitespace().collect();

        let resp = match parts[0] {
            "WR" => {
                ts.wr(parts[1], parts[2].to_string());
                "OK".to_string()
            }
            "RD" => format!("OK {}", ts.rd(parts[1])),
            "IN" => format!("OK {}", ts.inn(parts[1])),
            "EX" => {
                let svc = parts[3].parse().unwrap();
                if ts.ex(parts[1], parts[2], svc) {
                    "OK".to_string()
                } else {
                    "NO-SERVICE".to_string()
                }
            }
            _ => "ERROR".to_string(),
        };

        writeln!(writer, "{}", resp).unwrap();
    }
}

fn main() {
    let listener = TcpListener::bind("0.0.0.0:54321").unwrap();
    let ts = Arc::new(TupleSpace::new());

    println!("Linda Rust listening on 54321");

    for stream in listener.incoming() {
        let ts = ts.clone();
        thread::spawn(|| handle(stream.unwrap(), ts));
    }
}
