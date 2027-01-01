#!/usr/bin/env python3
"""Baja los datos geograficos abiertos de un territorio y deja solo lo que cae en su recuadro (territorios.py).

    TERRITORIO=este python3 descargar.py CARPETA [VERSION]

  Overture Maps  (calles, conexiones, edificios, lugares, limites, usos del suelo): ODbL, CDLA-Permissive y CC0 segun la fuente
  Copernicus DEM GLO-30 (relieve de 30 m)

Solo se piden trozos: de cada archivo se lee el indice y despues los bloques que tocan el recuadro. Nada de Google Maps."""
import concurrent.futures as cf
import io
import json
import pathlib
import re
import sys
import time
import urllib.request

import pyarrow as pa
import pyarrow.compute as pc
import pyarrow.parquet as pq

from territorios import T

BASE = "https://overturemaps-us-west-2.s3.amazonaws.com/"
DEM = "https://copernicus-dem-30m.s3.amazonaws.com/Copernicus_DSM_COG_10_S{0}_00_W077_00_DEM/Copernicus_DSM_COG_10_S{0}_00_W077_00_DEM.tif"
DEM2 = DEM.replace("W077", "W078")
BOX = T["recuadro"]                                # oeste, sur, este, norte
TYPES = ["divisions/type=division_area", "divisions/type=division", "transportation/type=segment", "transportation/type=connector", "buildings/type=building",
         "places/type=place", "base/type=infrastructure", "base/type=land_use", "base/type=water", "base/type=land"]


def get(url, a=None, b=None):
    for k in range(6):
        try:
            r = urllib.request.Request(url, headers={"Range": f"bytes={a}-{b}"} if a is not None else {})
            with urllib.request.urlopen(r, timeout=90) as f:
                return f.read()
        except OSError:
            if k == 5:
                raise
            time.sleep(2 ** k)


class Remote(io.RawIOBase):
    """Archivo de solo lectura por trozos."""

    def __init__(self, url, size):
        self.url, self.size, self.at = url, size, 0
        self.tail_at = max(0, size - (1 << 20))
        self.tail = get(url, self.tail_at, size - 1)

    def readable(self): return True
    def seekable(self): return True
    def tell(self): return self.at

    def seek(self, o, w=0):
        self.at = o if w == 0 else self.at + o if w == 1 else self.size + o
        return self.at

    def read(self, n=-1):
        n = self.size - self.at if n is None or n < 0 else min(n, self.size - self.at)
        if n <= 0:
            return b""
        a = self.at
        self.at += n
        if a >= self.tail_at:
            return self.tail[a - self.tail_at:a - self.tail_at + n]
        return get(self.url, a, a + n - 1)

    def readinto(self, b):
        d = self.read(len(b))
        b[:len(d)] = d
        return len(d)


def listing(prefix):
    out, tok = [], ""
    while True:
        x = get(f"{BASE}?list-type=2&prefix={prefix}{tok}").decode()
        out += [(k, int(s)) for k, s in re.findall(r"<Key>([^<]*)</Key>.*?<Size>(\d+)</Size>", x)]
        m = re.search(r"<NextContinuationToken>([^<]*)<", x)
        if not m:
            return out
        tok = "&continuation-token=" + urllib.request.quote(m[1], safe="")


def scan(key, size):
    f = pq.ParquetFile(Remote(BASE + key, size))
    md = f.metadata
    col = {md.row_group(0).column(i).path_in_schema: i for i in range(md.num_columns)} if md.num_row_groups else {}
    keep = []
    for g in range(md.num_row_groups):
        rg = md.row_group(g)
        s = [rg.column(col[f"bbox.{c}"]).statistics for c in ("xmin", "xmax", "ymin", "ymax")]
        if all(q is not None and q.has_min_max for q in s) and (s[0].min > BOX[2] or s[1].max < BOX[0] or s[2].min > BOX[3] or s[3].max < BOX[1]):
            continue
        keep.append(g)
    if not keep:
        return None
    parts = []
    for g in keep:
        t = f.read_row_group(g)
        b = t["bbox"].combine_chunks()
        m = pc.and_(pc.and_(pc.less_equal(b.field("xmin"), BOX[2]), pc.greater_equal(b.field("xmax"), BOX[0])), pc.and_(pc.less_equal(b.field("ymin"), BOX[3]), pc.greater_equal(b.field("ymax"), BOX[1])))
        t = t.filter(m)
        if t.num_rows:
            parts.append(t)
    return pa.concat_tables(parts) if parts else None


def main():
    out = pathlib.Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    rel = sys.argv[2] if len(sys.argv) > 2 else sorted(set(re.findall(r"release/(\d[^/<]*)/", get(f"{BASE}?list-type=2&prefix=release/&delimiter=/").decode())))[-1]
    info = {"overture": rel, "recuadro": BOX, "bajado": time.strftime("%Y-%m-%d"), "capas": {}}
    for s in ("12", "13"):
        for u in (DEM, DEM2):
            u = u.format(s)
            p = out / u.rsplit("/", 1)[1]
            if not p.exists():
                try:
                    p.write_bytes(get(u))
                except OSError as e:
                    print("sin", p.name, e)
    for t in TYPES:
        name = t.split("=")[1]
        p = out / f"{name}.parquet"
        if not p.exists():
            files, tabs = listing(f"release/{rel}/theme={t}/"), []
            with cf.ThreadPoolExecutor(12) as ex:
                for r in ex.map(lambda a: scan(*a), files):
                    if r is not None:
                        tabs.append(r)
            if not tabs:
                print(name, "vacio")
                continue
            pq.write_table(pa.concat_tables(tabs, promote_options="default"), p, compression="zstd")
        n = pq.ParquetFile(p).metadata.num_rows
        info["capas"][name] = n
        print(f"{name}: {n}", flush=True)
    (out / "origen.json").write_text(json.dumps(info, indent=1))


main()
