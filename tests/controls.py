import os,sys,tempfile,subprocess,pathlib
with tempfile.TemporaryDirectory() as d:
    scripts={
      'nmcli':'echo enabled', 'bluetoothctl':'echo "Powered: no"',
      'pactl':'''case "$1" in
get-sink-volume) echo "Volume: $(cat "$MOCK_VOLUME")%";;
get-sink-mute) echo "Mute: no";;
set-sink-volume) printf '%s' "${3%%%}" > "$MOCK_VOLUME";;
esac''',
      'brightnessctl':'echo "mock,backlight,65,65%,100"', 'playerctl':'echo "Test song"'}
    for name,body in scripts.items():
        p=pathlib.Path(d,name);p.write_text('#!/bin/sh\n'+body+'\n');p.chmod(0o700)
    v=pathlib.Path(d,'volume');v.write_text('42')
    subprocess.run([sys.argv[1]],env=dict(os.environ,PATH=d+':'+os.environ['PATH'],MOCK_VOLUME=str(v)),check=True)
