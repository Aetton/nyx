#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Area(pub i32, pub i32, pub i32, pub i32);

/// Physical pixels. Reject the entire layout if any tile would be too small.
pub fn tiles(Area(x, y, w, h): Area, count: usize, dwindle: bool) -> Option<Vec<Area>> {
    Config::default().arrange(Area(x,y,w,h), count, dwindle)
}

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Config {
    pub auto: bool,
    pub layout: String,
    pub gap: i32,
    pub margin: i32,
    pub master_percent: i32,
    pub exclude_classes: Vec<String>,
}

impl Default for Config {
    fn default() -> Self {
        Self::parse(include_str!("../nyx.toml")).unwrap()
    }
}

impl Config {
    pub fn parse(raw: &str) -> Result<Self,String> {
        let c: Self = toml::from_str(raw).map_err(|e| e.to_string())?;
        if !(0..=100).contains(&c.gap) || !(0..=100).contains(&c.margin)
            || !(20..=80).contains(&c.master_percent)
            || !matches!(c.layout.as_str(), "master" | "dwindle") {
            return Err("Invalid layout, gap, margin or master_percent".into());
        }
        Ok(c)
    }

    pub fn arrange(&self, Area(x,y,w,h): Area, count: usize, dwindle: bool) -> Option<Vec<Area>> {
    let (g,m) = (self.gap,self.margin);
    let (mut x, mut y, mut w, mut h) = (x + m, y + m, w - 2*m, h - 2*m);
    let mut result = Vec::new();
    for i in 0..count {
        let remaining = (count - i) as i32;
        if remaining == 1 {
            result.push(Area(x, y, w, h));
        } else if (dwindle && w >= h) || (!dwindle && i == 0) {
            let width = (w - g) * (if dwindle { 50 } else { self.master_percent }) / 100;
            result.push(Area(x, y, width, h));
            x += width + g;
            w -= width + g;
        } else {
            let rows = if dwindle { 2 } else { remaining };
            let height = (h + g) / rows - g;
            result.push(Area(x, y, w, height));
            y += height + g;
            h -= height + g;
        }
    }
    result.iter().all(|a| a.2 >= 220 && a.3 >= 120).then_some(result)
}

}

pub fn neighbor(src: Area, targets: &[Area], dx:i64, dy:i64) -> Option<usize> {
    let center = |Area(x,y,w,h):Area| (2*x as i64+w as i64,2*y as i64+h as i64);
    let (x,y) = center(src);
    targets.iter().enumerate().filter_map(|(i,&r)| {
        let (a,b) = center(r);
        let forward = (a-x)*dx+(b-y)*dy;
        let side = ((a-x)*dy-(b-y)*dx).abs();
        (forward>0).then_some((forward+2*side,i))
    }).min().map(|(_,i)|i)
}

#[test]
fn direction() {
    let a=Area(0,0,500,500);
    let b=[a,Area(510,500,500,500),Area(510,0,500,500)];
    assert_eq!(neighbor(a,&b,1,0),Some(2));
    assert_eq!(neighbor(a,&b,-1,0),None);
}

#[test]
fn settings() {
    let raw=include_str!("../nyx.toml");
    assert!(Config::parse(&raw.replace("gap = 8","gap = -1")).is_err());
    let mut c=Config::default();
    c.margin=0;
    c.gap=0;
    c.master_percent=60;
    assert_eq!(c.arrange(Area(0,0,1000,600),2,false).unwrap()[0].2,600);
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
