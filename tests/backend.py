import os, subprocess, sys
script=sys.argv[1]
for env,expected in [({},'none'),({'DISPLAY':':90'},'x11'),({'WAYLAND_DISPLAY':'wayland-0'},'wayland'),({'DISPLAY':':90','WAYLAND_DISPLAY':'wayland-0'},'wayland')]:
    e=os.environ.copy()
    for key in ('DISPLAY','WAYLAND_DISPLAY'): e.pop(key,None)
    e.update(env)
    assert subprocess.check_output([script,'detect'],env=e,text=True).strip()==expected
assert subprocess.run([script,'invalid'],capture_output=True).returncode==2
