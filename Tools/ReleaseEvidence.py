"""Validate actual game-generated CSVs. Fixture tests do not substitute for execution."""
import csv
import math
from pathlib import Path

def rows(path):
    with Path(path).open(encoding="utf-8-sig",newline="") as src:
        reader=csv.DictReader(src)
        if not reader.fieldnames or len(reader.fieldnames)!=len(set(reader.fieldnames)):
            raise ValueError("Missing/duplicate CSV columns")
        data=list(reader)
        if any(None in row or any(value is None for value in row.values()) for row in data):
            raise ValueError("Malformed CSV row")
        return data

def integer(row,key,low=0,high=None):
    try: value=int(row[key])
    except (KeyError,TypeError,ValueError) as error: raise ValueError(f"Invalid {key}") from error
    if value<low or (high is not None and value>high):raise ValueError(f"Out of range {key}: {value}")
    return value

def number(row,key,low=0,high=None):
    try: value=float(row[key])
    except (KeyError,TypeError,ValueError) as error: raise ValueError(f"Invalid {key}") from error
    if not math.isfinite(value) or value<low or (high is not None and value>high):raise ValueError(f"Out of range {key}: {value}")
    return value

def validate_series(path):
    data=rows(path);seen=set()
    if len(data)!=90:raise ValueError("WardSeries needs 90 matches")
    for row in data:
        run=integer(row,"Run",0,29);variant=integer(row,"Variant",0,2);job=integer(row,"Job",0,2)
        key=(run,variant)
        if key in seen or job!=run%3:raise ValueError("Duplicate or incorrect series fixture")
        seen.add(key)
        p=integer(row,"Patient",0,7);m=integer(row,"Medical",0,7);elapsed=number(row,"Seconds",0,90.01)
        if max(p,m)<7 and elapsed<89.9:raise ValueError("Unfinished series match")
        if p==m==7:raise ValueError("Both teams reached score cap")
        for key in ("PlayerDamage","CpuDamage","QuickKO","Calls","Knocks","Shots","PeakShots","MemoryMiB"):
            integer(row,key)
        integer(row,"EndHP",0,100);number(row,"PrivateSeconds",0,90.1);number(row,"CartSeconds",0,90.1)
    return len(data)

def validate_matrix(path):
    data=rows(path)
    if len(data)!=90:raise ValueError("WardMatrix needs 90 matches")
    seen=set()
    summary={}
    for row in data:
        run=integer(row,"Run",0,89);d=integer(row,"Difficulty",0,2);a=integer(row,"Arena",0,1);p=integer(row,"Preset",0,2)
        seed=integer(row,"Seed",51833,51837);role=integer(row,"Role",0,2)
        if (d,a,p,seed,role)!=(run//30,(run//15)%2,(run//5)%3,51833+run%5,(run%5)%3) or run in seen:
            raise ValueError("Duplicate or incorrect matrix fixture")
        seen.add(run)
        target,duration=((7,90),(3,45),(10,120))[p]
        if integer(row,"Target")!=target or integer(row,"Duration")!=duration:raise ValueError("Wrong game preset")
        if integer(row,"Finished",0,1)!=1 or integer(row,"Finite",0,1)!=1:raise ValueError("Unfinished or non-finite simulation")
        left=number(row,"Remaining",0,duration);elapsed=number(row,"Elapsed",0,duration+.1)
        if abs(left+elapsed-duration)>.1:raise ValueError("Inconsistent time")
        patient=integer(row,"Patient",0,target);medical=integer(row,"Medical",0,target)
        if (max(patient,medical)<target and left>.01) or patient==medical==target:raise ValueError("Invalid terminal score")
        for name in ("QuickKO","Shots","PeakShots","PlayerDamage","CpuDamage"):integer(row,name)
        entry=summary.setdefault(str(d),{"matches":0,"playerDamage":0,"cpuDamage":0,"quickKO":0})
        entry["matches"]+=1;entry["playerDamage"]+=integer(row,"PlayerDamage")
        entry["cpuDamage"]+=integer(row,"CpuDamage");entry["quickKO"]+=integer(row,"QuickKO")
    return summary
