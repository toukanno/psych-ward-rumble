import csv,tempfile,unittest
from pathlib import Path
from ReleaseEvidence import validate_matrix,validate_series

def matrix():
    for run in range(90):
        p=run//5%3;target,duration=((7,90),(3,45),(10,120))[p]
        yield dict(Run=run,Difficulty=run//30,Arena=run//15%2,Preset=p,Seed=51833+run%5,Role=run%5%3,
            Patient=target,Medical=1,Elapsed=15,Remaining=duration-15,Target=target,Duration=duration,Finished=1,
            Finite=1,QuickKO=0,Shots=100,PeakShots=8,PlayerDamage=100,CpuDamage=200)
def series():
    for run in range(30):
        for variant in range(3):
            yield dict(Run=run,Variant=variant,Job=run%3,Patient=7,Medical=2,Seconds=43,
                PlayerDamage=400,CpuDamage=800,QuickKO=0,Calls=1,Knocks=0,Shots=200,PeakShots=9,
                EndHP=50,PrivateSeconds=1,CartSeconds=3,MemoryMiB=4000)
class Evidence(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup);self.path=Path(temp.name)/"data.csv"
    def write(self,data):
        data=list(data)
        with self.path.open("w",newline="") as f:
            w=csv.DictWriter(f,fieldnames=list(data[0]));w.writeheader();w.writerows(data)
    def test_valid(self):
        self.write(matrix());self.assertEqual(validate_matrix(self.path)["2"]["matches"],30)
        self.write(series());self.assertEqual(validate_series(self.path),90)
    def test_missing_duplicate(self):
        data=list(matrix());data[-1]=data[0];self.write(data)
        with self.assertRaises(ValueError):validate_matrix(self.path)
        self.write(data[:-1])
        with self.assertRaises(ValueError):validate_matrix(self.path)
    def test_matrix_bad(self):
        for key,value in (("Finite",0),("Finished",0),("Target",500),("Elapsed","nan"),("Arena",1),("Remaining",0),("Patient",0)):
            data=list(matrix());data[0][key]=value;self.write(data)
            with self.assertRaises(ValueError,msg=key):validate_matrix(self.path)
    def test_series_bad(self):
        data=list(series());data[0]["Patient"]=6;self.write(data)
        with self.assertRaises(ValueError):validate_series(self.path)
        data=list(series());data[0]["MemoryMiB"]=-1;self.write(data)
        with self.assertRaises(ValueError):validate_series(self.path)
if __name__=="__main__":unittest.main()
