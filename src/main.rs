#[cfg(not(windows))]
fn main() {
    eprintln!("NYX requires Windows");
}

#[cfg(windows)]
fn main() {
    windows::run();
}

#[cfg(windows)]
mod windows {
    use nyx::{Config, Area, neighbor};
    use std::{mem::zeroed, ptr::null_mut, io::Error};
    use windows_sys::Win32::{
        Foundation::{HWND, RECT},
        Graphics::Gdi::*,
        UI::{HiDpi::*, Input::KeyboardAndMouse::*, WindowsAndMessaging::*},
    };

    struct Window {
        handle: HWND,
        pid: u32,
        original: Area,
    }

    unsafe fn process(h: HWND) -> u32 {
        let mut pid = 0;
        GetWindowThreadProcessId(h, &mut pid);
        pid
    }

    unsafe fn normal(h: HWND) -> bool {
        {
            let mut cloaked = 0u32;
            use windows_sys::Win32::Graphics::Dwm::*;
            if DwmGetWindowAttribute(h, DWMWA_CLOAKED as u32, (&mut cloaked as *mut u32).cast(), 4) != 0 || cloaked != 0 {
                return false;
            }
        }
        IsWindowVisible(h) != 0 && IsIconic(h) == 0 && IsZoomed(h) == 0
    }

    unsafe fn place(h: HWND, Area(x,y,w,height): Area) {
        if SetWindowPos(h, null_mut(), x,y,w,height,
            SWP_NOACTIVATE | SWP_NOZORDER | SWP_ASYNCWINDOWPOS) == 0 {
            eprintln!("Move failed: {}", Error::last_os_error());
        }
    }

    impl Drop for Window {
        fn drop(&mut self) {
            unsafe {
                if process(self.handle) == self.pid && normal(self.handle) {
                    place(self.handle, self.original);
                }
            }
        }
    }

    unsafe fn add(windows: &mut Vec<Window>, h: HWND) {
        if windows.iter().any(|w| w.handle == h) {
            return;
        }
        let mut r: RECT = zeroed();
        let pid = process(h);
        if pid == 0 || !normal(h) || !GetWindow(h, GW_OWNER).is_null()
            || GetWindowLongW(h, GWL_STYLE) as u32 & WS_THICKFRAME == 0
            || GetWindowRect(h, &mut r) == 0 {
            eprintln!("Select a normal resizable window");
            return;
        }
        windows.push(Window { handle:h, pid,
            original:Area(r.left,r.top,r.right-r.left,r.bottom-r.top) });
    }

    unsafe fn arrange(windows: &[Window], dwindle: bool, config: &Config) {
        let mut groups = std::collections::HashMap::<_,Vec<HWND>>::new();
        for w in windows {
            if normal(w.handle) {
                let monitor = MonitorFromWindow(w.handle, MONITOR_DEFAULTTONEAREST);
                groups.entry(monitor).or_default().push(w.handle);
            }
        }
        for (monitor, handles) in groups {
            let mut info: MONITORINFO = zeroed();
            info.cbSize = std::mem::size_of::<MONITORINFO>() as u32;
            if GetMonitorInfoW(monitor, &mut info) == 0 { continue; }
            let r = info.rcWork;
            let area = Area(r.left,r.top,r.right-r.left,r.bottom-r.top);
            if let Some(targets) = config.arrange(area, handles.len(), dwindle) {
                for (h, target) in handles.into_iter().zip(targets) {
                    place(h, target);
                }
            } else {
                eprintln!("Not enough space on this monitor");
            }
        }
    }

    fn read_config() -> Result<Config,String> {
        let path = std::env::current_exe().map_err(|e|e.to_string())?.with_file_name("nyx.toml");
        match std::fs::read_to_string(path) {
            Ok(raw) => Config::parse(&raw),
            Err(e) if e.kind()==std::io::ErrorKind::NotFound => Ok(Config::default()),
            Err(e) => Err(e.to_string()),
        }
    }

    unsafe extern "system" fn collect(h: HWND, data: isize) -> i32 {
        (*(data as *mut Vec<HWND>)).push(h);
        1
    }

    unsafe fn candidate(h: HWND, config: &Config) -> bool {
        if IsWindowVisible(h)==0 || !GetWindow(h,GW_OWNER).is_null()
            || GetWindowTextLengthW(h)==0
            || GetWindowLongW(h,GWL_EXSTYLE) as u32 & (WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE)!=0
            || GetWindowLongW(h,GWL_STYLE) as u32 & (WS_CAPTION|WS_THICKFRAME)!=(WS_CAPTION|WS_THICKFRAME)
            || !normal(h) { return false; }
        let mut buf=[0u16;256];
        let n=GetClassNameW(h,buf.as_mut_ptr(),256);
        let class=String::from_utf16_lossy(&buf[..n as usize]);
        n>0 && !matches!(class.as_str(),"Progman"|"WorkerW"|"Shell_TrayWnd"|"#32770")
            && !config.exclude_classes.iter().any(|e|e.eq_ignore_ascii_case(&class))
    }

    unsafe fn focus(windows:&[Window], key:u8) {
        let (dx,dy)=match key { b'H'=>(-1,0),b'J'=>(0,1),b'K'=>(0,-1),_=>(1,0) };
        let mut handles=Vec::new();
        let mut boxes=Vec::new();
        for w in windows {
            let mut r: RECT=zeroed();
            if normal(w.handle) && GetWindowRect(w.handle,&mut r)!=0 {
                handles.push(w.handle);
                boxes.push(Area(r.left,r.top,r.right-r.left,r.bottom-r.top));
            }
        }
        let h=GetForegroundWindow();
        if let Some(i)=handles.iter().position(|&x|x==h) {
            if let Some(j)=neighbor(boxes[i],&boxes,dx,dy) {
                if SetForegroundWindow(handles[j])==0 { eprintln!("Focus denied"); }
            }
        }
    }

    pub fn run() {
        unsafe {
            if SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2).is_null() {
                eprintln!("{}", Error::last_os_error());
                return;
            }
            let mut config=match read_config() {
                Ok(c)=>c, Err(e)=>{eprintln!("{e}");return;}
            };
            for key in b"T APRQHJKL" {
                if RegisterHotKey(null_mut(), *key as i32, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT,
                                  *key as u32) == 0 {
                    eprintln!("Ctrl+Alt+{} unavailable: {}", *key as char, Error::last_os_error());
                    return;
                }
            }
            println!("Ctrl+Alt + A auto / T toggle / Space layout / HJKL focus / P promote / R reload / Q restore");
            let mut windows: Vec<Window> = Vec::new();
            let mut ignored=std::collections::HashMap::new();
            let mut previous=Vec::new();
            let mut dwindle=config.layout=="dwindle";
            let mut msg: MSG = zeroed();
            if SetTimer(null_mut(),0,350,None)==0 { eprintln!("Timer failed"); return; }
            println!("Auto: {}",config.auto);
            while GetMessageW(&mut msg, null_mut(), 0, 0) > 0 {
                if msg.message!=WM_HOTKEY && msg.message!=WM_TIMER { continue; }
                if msg.message==WM_TIMER && GetAsyncKeyState(1)<0 { continue; }
                windows.retain(|w| process(w.handle) == w.pid);
                ignored.retain(|&h,pid| process(h)==*pid);
                let hot=msg.message==WM_HOTKEY;
                if hot {
                    let h=GetForegroundWindow();
                    match msg.wParam as u8 {
                        b'Q'=>break,
                        b'A'=>{config.auto=!config.auto;println!("Auto: {}",config.auto);}
                        b'T'=>{
                            if let Some(i)=windows.iter().position(|w|w.handle==h) {
                                ignored.insert(h,windows[i].pid);
                                windows.remove(i);
                            } else {
                                ignored.remove(&h);
                                add(&mut windows,h);
                            }
                        }
                        b' '=>dwindle=!dwindle,
                        b'P'=>if let Some(i)=windows.iter().position(|w|w.handle==h) {
                            let w=windows.remove(i);
                            windows.insert(0,w);
                        },
                        b'R'=>match read_config() {
                            Ok(c)=>{ config=c; dwindle=config.layout=="dwindle"; println!("Auto: {}",config.auto); }
                            Err(e)=>{eprintln!("Keeping settings: {e}");}
                        },
                        key=>{ focus(&windows,key); continue; }
                    }
                }
                if config.auto {
                    let mut all: Vec<HWND>=Vec::new();
                    if EnumWindows(Some(collect),(&mut all as *mut Vec<HWND>) as isize)!=0 {
                        for h in all {
                            if !ignored.contains_key(&h) && !windows.iter().any(|w|w.handle==h)
                                && candidate(h,&config) { add(&mut windows,h); }
                        }
                    }
                }
                let current: Vec<_>=windows.iter().filter(|w|normal(w.handle))
                    .map(|w|(w.handle,MonitorFromWindow(w.handle,MONITOR_DEFAULTTONEAREST))).collect();
                if hot || current!=previous {
                    arrange(&windows,dwindle,&config);
                    previous=current;
                }
            }
        }
    }
}
