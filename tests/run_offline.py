"""Run the Windows CPU/fixture suite, without starting Bedrock or opening a browser.

Use --soak for long simulated HUD runs, --instance PATH to read vanilla
language files / Lamium overrides, --history PATH for a local Git checkout
containing tags v2.0.1 to v2.0.8. The 26.60 SDK and C++ headers must already
be present. Historical publication tools and screenshot generators are excluded.
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import os
import subprocess
import sys

TESTS=Path(__file__).resolve().parent
ROOT=TESTS.parent
sys.path.insert(0,str(ROOT))
import build

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--soak',action='store_true')
    parser.add_argument('--jobs',type=int,choices=range(1,5),default=2)
    parser.add_argument('--instance',type=Path)
    parser.add_argument('--history',type=Path)
    args=parser.parse_args()
    build.toolchain()
    output=build.BUILD/'offline'
    output.mkdir(parents=True,exist_ok=True)
    base=os.environ.copy()
    base['PYTHONUTF8']='1'
    base.pop('PEEK_CHECK_LAMIUM',None)
    base.pop('PEEK_MENU_LONG_FRAMES',None)
    base['PEEK_MENU_TEST_BUILD']=str(output/'menu_test')
    if args.soak:
        base['PEEK_MENU_LONG_FRAMES']='1'
    if args.instance:
        args.instance=args.instance.resolve(strict=True)
        settings=args.instance/'mods/Lamium/config/settings.json'
        if settings.is_file() and (settings.parent.parent/'manifest.json').is_file():
            base['PEEK_CHECK_LAMIUM']=str(settings)
    # Run the long UI case first so the other worker can compile small tests.
    cases=sorted(TESTS.glob('*_test.py'),key=lambda p:(p.stem!='menu_test',p.name))
    cases.extend(sorted(p for p in TESTS.glob('*.cpp') if p.stem not in ('showcase','gear_instance')))
    if args.instance:
        cases.append(TESTS/'gear_instance.cpp')
    if args.history:
        args.history=args.history.resolve(strict=True)
        cases.append(ROOT/'compatibility.py')
    def check(path):
        name=path.stem
        folder=output/name
        folder.mkdir(exist_ok=True)
        if path.suffix=='.cpp':
            exe=folder/'test.exe'
            params=[args.instance] if name=='gear_instance' else []
            commands=[(folder,['clang-cl.exe','/nologo','/std:c++20','/MD','/O2','/EHsc',
                               '/utf-8',path,'/Fe:test.exe']),(folder,[exe,*params])]
        else:
            params=['--history',args.history] if name=='compatibility' else []
            commands=[(ROOT,[sys.executable,'-B',path,*params])]
        flags=subprocess.CREATE_NO_WINDOW | subprocess.BELOW_NORMAL_PRIORITY_CLASS
        with (output/(name+'.log')).open('wb') as log:
            for cwd,cmd in commands:
                result=subprocess.run(cmd,env=base,cwd=cwd,stdout=log,stderr=subprocess.STDOUT,
                                      creationflags=flags)
                if result.returncode:
                    print('FAIL',name,flush=True)
                    return False
        print('PASS',name,flush=True)
        return True
    with ThreadPoolExecutor(args.jobs) as pool:
        results=list(pool.map(check,cases))
    print(sum(results),'/',len(cases))
    return 0 if all(results) else 1

if __name__=='__main__':
    raise SystemExit(main())
