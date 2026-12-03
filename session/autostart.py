#!/usr/bin/env python3
"""Conservative XDG autostart subset; delegate Exec parsing to gio."""
import configparser, os, pathlib, shutil, subprocess

def entries(home, dirs):
    seen=set()
    for base in [home,*dirs]:
        if not base or not os.path.isabs(base): continue
        for f in sorted((pathlib.Path(base)/'autostart').glob('*.desktop')):
            if f.name in seen: continue
            seen.add(f.name)
            c=configparser.ConfigParser(interpolation=None,strict=False)
            try:
                c.read(f,encoding='utf-8'); s=c['Desktop Entry']
                if s.get('Type')!='Application' or s.getboolean('Hidden',fallback=False): continue
                if not s.getboolean('X-GNOME-Autostart-enabled',fallback=True): continue
                if s.get('OnlyShowIn') and 'Aurora' not in s['OnlyShowIn'].split(';'): continue
                if 'Aurora' in s.get('NotShowIn','').split(';'): continue
                if s.get('TryExec') and not shutil.which(s['TryExec']): continue
                if not s.get('Exec'): continue
                yield f
            except (OSError,ValueError,KeyError,configparser.Error): continue

if __name__=='__main__':
    home=os.environ.get('XDG_CONFIG_HOME') or os.path.expanduser('~/.config')
    dirs=(os.environ.get('XDG_CONFIG_DIRS') or '/etc/xdg').split(':')
    for f in entries(home,dirs):
        try: subprocess.Popen(['gio','launch',str(f)],stdin=subprocess.DEVNULL)
        except OSError as e: print(e)
