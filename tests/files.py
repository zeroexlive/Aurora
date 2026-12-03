import pathlib, subprocess, sys, tempfile
with tempfile.TemporaryDirectory() as t:
 p=pathlib.Path(t); a=p/'source'; b=p/'dest'; a.write_bytes(b'hello\0world')
 def copy(x,y): return subprocess.run([sys.argv[1],'--test-copy',str(x),str(y)]).returncode
 assert copy(a,b)==0 and b.read_bytes()==a.read_bytes()
 assert copy(a,b)!=0 and b.read_bytes()==a.read_bytes()
 link=p/'link'; link.symlink_to(a)
 assert copy(link,p/'other')!=0 and not (p/'other').exists()
 assert copy(p,p/'other')!=0
 assert copy(a,a)!=0 and a.read_bytes()==b'hello\0world'
