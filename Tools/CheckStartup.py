"""Audit a Ward editor log launched with -LogCmds="LogAutomationTest VeryVerbose"."""
import json
import re
import sys
from pathlib import Path

def inspect(path):
    lines=path.read_text(encoding='utf-8-sig',errors='replace').splitlines()
    wanted=('FUnifiedErrorTest_CreateErrorMessage','FUnifiedErrorTest_CreateErrorMessageWithContext','FStructuredLogFormatTest')
    results={}
    for name in wanted:
        rows=[line.split(name+': ',1)[1] for line in lines if 'LogAutomationTest: '+name+': ' in line]
        if len(rows)!=1 or not rows[0].startswith(('成功','Success')):
            raise ValueError(f'{name}: {rows}')
        results[name]=rows[0]
    errors=[line for line in lines if re.search(r': (Error|Fatal):',line)]
    if errors: raise ValueError('\n'.join(errors[:10]))
    original=[line.split('(was ')[-1].rstrip(')') for line in lines if 'LogTemp: Display: Ward reference language for' in line]
    restored=[line.split('language ')[-1] for line in lines if 'LogTemp: Display: Ward restored language ' in line]
    if len(original)!=3 or original!=restored:
        raise ValueError(f'Language mismatch {original} -> {restored}')
    timing=[line for line in lines if 'Warning: Smoke tests took' in line]
    if timing:raise ValueError(timing[0])
    load=[re.search(r'Ward reference keys (\d+) in ([\d.]+) ms',line) for line in lines if 'Ward reference keys' in line]
    if len(load)!=1 or not load[0] or int(load[0][1])==0:raise ValueError('Missing localization fixture data')
    durations={k:float(re.search(r'\(([\d.]+)ms\)',v)[1]) for k,v in results.items()}
    return dict(results=results,errors=len(errors),editorLanguage=restored[0],
                referenceKeys=int(load[0][1]),resourceReadMs=float(load[0][2]),
                fixtureMs=round(sum(durations.values()),3),timingWarnings=timing)

if __name__=='__main__':
    print(json.dumps(inspect(Path(sys.argv[1])),indent=2))

