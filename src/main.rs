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
    use nyx::{tiles, Area};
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

    unsafe fn toggle(windows: &mut Vec<Window>) {
        let h = GetForegroundWindow();
        if let Some(i) = windows.iter().position(|w| w.handle == h) {
            windows.remove(i);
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

    unsafe fn arrange(windows: &[Window], dwindle: bool) {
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
            if let Some(targets) = tiles(area, handles.len(), dwindle) {
                for (h, target) in handles.into_iter().zip(targets) {
                    place(h, target);
                }
            } else {
                eprintln!("Not enough space on this monitor");
            }
        }
    }

    pub fn run() {
        // All HWND operations and the message queue belong to this thread.
        unsafe {
            if SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2).is_null() {
                eprintln!("{}", Error::last_os_error());
                return;
            }
            for key in b"TLPRQ" {
                if RegisterHotKey(null_mut(), *key as i32, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT,
                                  *key as u32) == 0 {
                    eprintln!("Ctrl+Alt+{} unavailable: {}", *key as char, Error::last_os_error());
                    return;
                }
            }
            println!("NYX | Ctrl+Alt + T toggle, L layout, P promote, R refresh, Q restore and exit");
            let mut windows: Vec<Window> = Vec::new();
            let mut dwindle = false;
            let mut msg: MSG = zeroed();
            while GetMessageW(&mut msg, null_mut(), 0, 0) > 0 {
                if msg.message != WM_HOTKEY { continue; }
                windows.retain(|w| process(w.handle) == w.pid);
                match msg.wParam as u8 {
                    b'Q' => break,
                    b'T' => toggle(&mut windows),
                    b'L' => dwindle = !dwindle,
                    b'P' => {
                        let h = GetForegroundWindow();
                        if let Some(i) = windows.iter().position(|w| w.handle == h) {
                            let w = windows.remove(i);
                            windows.insert(0, w);
                        }
                    }
                    _ => {}
                }
                arrange(&windows, dwindle);
            }
        }
    }
}
