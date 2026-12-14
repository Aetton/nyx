#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Area(pub i32, pub i32, pub i32, pub i32);

/// Physical pixels. Reject the entire layout if any tile would be too small.
pub fn tiles(Area(x, y, w, h): Area, count: usize, dwindle: bool) -> Option<Vec<Area>> {
    let (mut x, mut y, mut w, mut h) = (x + 12, y + 12, w - 24, h - 24);
    let mut result = Vec::new();
    for i in 0..count {
        let remaining = (count - i) as i32;
        if remaining == 1 {
            result.push(Area(x, y, w, h));
        } else if (dwindle && w >= h) || (!dwindle && i == 0) {
            let width = (w - 8) * (if dwindle { 50 } else { 55 }) / 100;
            result.push(Area(x, y, width, h));
            x += width + 8;
            w -= width + 8;
        } else {
            let rows = if dwindle { 2 } else { remaining };
            let height = (h + 8) / rows - 8;
            result.push(Area(x, y, w, height));
            y += height + 8;
            h -= height + 8;
        }
    }
    result.iter().all(|a| a.2 >= 220 && a.3 >= 120).then_some(result)
}

#[test]
fn negative_origin() {
    assert_eq!(tiles(Area(-1920, 0, 1920, 1080), 1, false),
               Some(vec![Area(-1908, 12, 1896, 1056)]));
}

#[test]
fn reject_tiny() {
    assert!(tiles(Area(0, 0, 400, 300), 2, true).is_none());
}

#[test]
fn disjoint() {
    for mode in [false, true] {
        for n in 1..=5 {
            let boxes = tiles(Area(0, 0, 1920, 1080), n, mode).unwrap();
            assert_eq!(boxes.len(), n);
            for (i, &Area(x,y,w,h)) in boxes.iter().enumerate() {
                assert!(x >= 12 && y >= 12 && x+w <= 1908 && y+h <= 1068);
                for &Area(a,b,_,_) in &boxes[i+1..] {
                    assert!(x+w+8 <= a || y+h+8 <= b);
                }
            }
        }
    }
}
