"""Create a fresh Full Auto tools/layout stage from visible repository source, pinned dependencies and locally supplied SDK release. No game files are distributed or downloaded."""
from pathlib import Path,PurePosixPath
import argparse,json,hashlib,zipfile,urllib.request,subprocess,os,re,shutil
repo=Path(__file__).resolve().parents[1];tools=repo/'source-tools';h=lambda a:hashlib.sha256(a).hexdigest();g=lambda a:hashlib.sha1(b'blob '+str(len(a)).encode()+b'\0'+a).hexdigest()
lock=json.loads((tools/'release-source-lock.json').read_text());ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--sdk-package',required=True,type=Path,help='Local official FullAuto v0.5.0 Windows ZIP, used only for pinned SDK toolchain binaries');ap.add_argument('--out',required=True,type=Path,help='Fresh folder for materialized tools, never an existing install');ap.add_argument('--rex-cache',type=Path,help='Optional local pinned RexLiveless checkout; otherwise fetch only locked public source/notice/font/icon files');ap.add_argument('--straight-to-game',action='store_true',help='Declare the direct Play path in a new candidate manifest; verify the actual behavior before distribution');a=ap.parse_args();out=a.out.resolve();assert not out.exists() and not out.is_relative_to(repo), 'Choose a fresh folder outside the source repository.'
assert h(a.sdk_package.read_bytes())==lock['release_sha256'],'Unexpected SDK dependency ZIP hash; use exact v0.5.0 release.'
cache=out.parent/(out.name+'-rex-source-cache');assert not cache.exists();out.mkdir(parents=True);cache.mkdir();seen=set()
def safe(n):
 s=PurePosixPath(n);assert not s.is_absolute() and all(x not in ('','.','..') for x in n.split('/')) and '\\' not in n and ':' not in n;return s
def write(n,b):
 safe(n);q=out/n;assert q.resolve().is_relative_to(out) and not q.exists();q.parent.mkdir(parents=True,exist_ok=True);q.write_bytes(b);seen.add(n)
def dep(n,blob):
 safe(n)
 if a.rex_cache:
  b=(a.rex_cache/n).read_bytes()
 else:
  url='https://raw.githubusercontent.com/SolarCookies/RexLiveless/'+lock['rexliveless_commit']+'/'+n
  req=urllib.request.Request(url,headers={'User-Agent':'FullAuto-Source-Build'});b=urllib.request.urlopen(req,timeout=30).read(16*1024*1024+1);assert len(b)<=16*1024*1024
 assert g(b)==blob or g(b.replace(b'\r\n',b'\n'))==blob, f'Pinned upstream blob mismatch: {n}'
 if g(b)!=blob:b=b.replace(b'\r\n',b'\n')
 return b
for r in lock['rexliveless_files']:
 n=r['path'];mode=r['mode'];q=cache/n;q.parent.mkdir(parents=True,exist_ok=True)
 if mode=='new':q.write_bytes((repo/'patches/rexliveless/validated_invite_info.h').read_bytes())
 else:q.write_bytes(dep(n,r['upstream_blob']))
for n in ('live_sessions.cpp','server_backend.cpp'):
 subprocess.run(['git','apply','--unidiff-zero','--check',str(repo/'patches/rexliveless'/(n+'.patch'))],cwd=cache,check=True)
 subprocess.run(['git','apply','--unidiff-zero',str(repo/'patches/rexliveless'/(n+'.patch'))],cwd=cache,check=True)
for r in lock['rexliveless_files']:
 b=(cache/r['path']).read_bytes();sha=r['exact_sha256']
 if h(b)!=sha:
  normal=b.replace(b'\r\n',b'\n');assert h(normal)==r['normalized_sha256'],'Normalized source mismatch: '+r['path'];crlf=set(r['crlf_indices']);b=b''.join(line[:-1]+b'\r\n' if i in crlf and line.endswith(b'\n') else line for i,line in enumerate(normal.splitlines(keepends=True)))
 assert h(b)==sha,'Exact RexLiveless source reconstruction failed: '+r['path'];write('port/thirdparty/rexliveless/'+r['path'],b)
embed=[]
for i,r in enumerate(lock['reference_images']):
 b=dep(r['path'],r['blob']);assert h(b)==r['sha256'] and b.startswith(b'\x89PNG\r\n\x1a\n');embed.append('static constexpr unsigned char kReferenceIcon%d[] = {\n'%i+',\n'.join(','.join(str(x) for x in b[j:j+32]) for j in range(0,len(b),32))+'\n};\n')
ref=''.join(embed).replace('\n','\r\n').encode();r=next(r for r in lock['entries'] if r['mode']=='generated_reference_icons');assert h(ref)==r['sha256'];write(r['path'],ref)
with zipfile.ZipFile(a.sdk_package) as sdk:
 for r in lock['entries']:
  n=r['path'];mode=r['mode']
  if mode in ('rexliveless','generated_reference_icons','rebuilt_preparer','stamp'):continue
  if mode=='sdk_binary_dependency':assert n.startswith('tools/sdk/') and PurePosixPath(n).suffix.lower() in ('.dll','.lib','.exe');b=sdk.read(n)
  else:assert mode=='repo_source';b=(repo/n).read_bytes()
  if n in ('recomplauncher.json','port/recomplauncher.json') and lock.get('candidate_manifest_sha256'):
   assert h(b) in (r['sha256'],lock['candidate_manifest_sha256']),f'Manifest identity mismatch: {n}'
   if a.straight_to_game or h(b)==lock['candidate_manifest_sha256']:
    b=(repo/'source-tools/recomplauncher.next.json').read_bytes();assert h(b)==lock['candidate_manifest_sha256'];j=json.loads(b);assert j['start']['opens']=='game' and all(x.get('id')!='frame_limit' for x in j['settings'])
   else:assert h(b)==r['sha256']
  else:assert h(b)==r['sha256'],f'Original release file identity mismatch: {n}'
  write(n,b)
compiler=Path(os.environ['WINDIR'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe';assert compiler.is_file(),'Install the Windows .NET Framework toolchain first.'
exe=out/'full_auto_prepare.exe';subprocess.run([str(compiler),'/nologo','/optimize+','/target:exe','/platform:anycpu','/out:'+str(exe),*[str(tools/'preparer'/n) for n in lock['preparer_order']]],check=True);assert exe.is_file();seen.add('full_auto_prepare.exe')
write('tools/svod-verifier-revision.txt',(h(exe.read_bytes())+'\n').encode('ascii'))
rev=hashlib.sha256(b'full-auto-windows-build-revision/1\n')
for n in sorted(n for n in seen if n=='recomplauncher.json' or n.startswith(('port/','tools/'))):
 b=n.encode('utf8');rev.update(len(b).to_bytes(4,'big'));rev.update(b);rev.update(hashlib.sha256((out/n).read_bytes()).digest())
write('tools/build-revision.txt',(rev.hexdigest()+'\n').encode('ascii'))
assert seen=={r['path'] for r in lock['entries']};print(f'Prepared {len(seen)} verified release-layout files; rebuilt preparer; revision {rev.hexdigest()}')
print('This is a tools-only stage. Bring your own legitimate local game copy and selected title update; run Start Full Auto.cmd or the documented RecompLauncher setup. No player data is overwritten.')
