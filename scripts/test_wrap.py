"""在 QEMU 中读取 VGA 颜色，核对蛇头与蛇身跨越四条边界的真实位置。"""
import time
from pathlib import Path
from test_qemu import QemuSession

out = Path("build/wrap")
W, H = 36, 17

def frame(q):
    path = out / "current.vga"
    path.unlink(missing_ok=True)
    q.cmd(f"pmemsave 0xb8000 4000 {path.as_posix()}", delay=0.035)
    for _ in range(20):
        if path.exists() and path.stat().st_size == 4000:
            data = path.read_bytes()
            break
        time.sleep(.005)
    else:
        raise RuntimeError("VGA dump missing")
    if b"GAME OVER" in data[::2]:
        raise AssertionError("unexpected game over")
    tiles = {(x,y):data[2*((y+4)*80 + 4 + x*2)+1]
             for y in range(H) for x in range(W)}
    heads = [p for p,attr in tiles.items() if attr==0x30]
    return (heads[0] if len(heads)==1 else None),tiles

def run():
    q = QemuSession("NebulaOS.iso", out)
    try:
        time.sleep(4.1)
        q.send_line("snake")
        q.send_key("2")
        last = None
        for name,source,dest,turn_at,key in [
            ("right",(35,8),(0,8),(4,8),"up"),
            ("up",(4,0),(4,16),(4,12),"left"),
            ("left",(0,12),(35,12),(31,12),"down"),
            ("down",(31,16),(31,0),(31,1),"q")]:
            deadline = time.monotonic()+10
            crossed = False
            while time.monotonic() < deadline:
                pos, tiles = frame(q)
                if pos is None or pos==last:
                    continue
                if pos==dest:
                    assert last==source and tiles[source]==0x20, (last,pos,tiles[source])
                    q.cmd(f"screendump {out.as_posix()}/{name}.ppm", delay=.01)
                    print(f"PASS {name}: {last} -> {pos}, body at {last}")
                    crossed = True
                last=pos
                if pos==turn_at and crossed:
                    q.send_key(key)
                    break
            else:
                raise AssertionError((name,last))
        time.sleep(.25)
        assert "nebula>" in "\n".join(q.dump_vga("exit"))
        print("PASS exit to Shell")
    finally:
        q.close()

if __name__ == "__main__":
    run()
