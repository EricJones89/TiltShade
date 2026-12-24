import json
import tempfile
import threading
import time
import unittest
from urllib.error import HTTPError
from urllib.request import Request, urlopen
from server import Leaderboard, Receipt, current_period, make_server

class CompetitionTest(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.db=self.tmp.name+"/scoreboard.sqlite3"
        self.board=Leaderboard(self.db)
        self.now=3000*604800
        self.week=current_period("W",self.now)

    def tearDown(self):
        self.tmp.cleanup()

    def receipt(self,name,score=100,stages=5,health=900,ms=75000,kind="W",period=None):
        return Receipt(kind,current_period(kind,self.now) if period is None else period,name,score,stages,health,ms)

    def test_period_boundary(self):
        self.assertEqual(current_period("W",345599),0)
        self.assertEqual(current_period("W",345600),1)
        self.assertEqual(current_period("D",86400),1)

    def test_cpp_interop_and_validation(self):
        code="TSR1|W|3000|Marble-12345678|9876|5|900|75000|G|4031bf90"
        self.assertEqual(Receipt.parse(code).code(),code)
        for bad in (code+"a",code.replace("9876","9999"),code.replace("|G|","|P|"),"junk",
                    self.receipt("HTML<script>").code(),self.receipt("Guest",stages=6).code(),
                    self.receipt("Guest",health=0).code(),self.receipt("Guest",ms=0).code()):
            with self.assertRaises(ValueError):
                Receipt.parse(bad)

    def test_sort_and_best_duplicate(self):
        for row in (self.receipt("A",200,4),self.receipt("b",100),self.receipt("B",90),
                    self.receipt("C",100,5,1000),self.receipt("D",100,5,900,70000)):
            self.board.submit(row.code(),self.now)
        self.assertEqual([r["alias"] for r in self.board.rankings("W",self.week,self.now)],["C","D","b","A"])
        self.assertEqual(self.board.rankings("W",self.week,self.now)[2]["score"],100)
        self.assertEqual(Leaderboard(self.db).rankings("W",self.week,self.now), self.board.rankings("W",self.week,self.now))
        self.board.submit(self.receipt("B",200).code(),self.now)
        self.assertEqual(self.board.rankings("W",self.week,self.now)[0]["alias"],"B")

    def test_limits_and_contests(self):
        with self.assertRaises(ValueError):
            self.board.submit(self.receipt("Old",period=self.week-2).code(),self.now)
        for i in range(100):
            self.board.submit(self.receipt(f"Guest{i}",i).code(),self.now)
        self.assertEqual(len(self.board.rankings("W",self.week,self.now)),64)
        self.assertEqual(self.board.rankings("W",self.week,self.now)[0]["alias"],"Guest99")
        self.board.submit(self.receipt("Today",100,1,kind="D").code(),self.now)
        self.assertEqual(len(self.board.rankings("D",current_period("D",self.now),self.now)),1)

    def test_http(self):
        service=make_server("127.0.0.1",0,self.db)
        thread=threading.Thread(target=service.serve_forever,daemon=True)
        thread.start()
        base=f"http://127.0.0.1:{service.server_port}"
        try:
            with urlopen(base+"/",timeout=3) as response:
                self.assertIn(b"TILTSHADE",response.read())
                self.assertIn("default-src 'none'", response.headers["Content-Security-Policy"])
            with urlopen(base+"/v1/periods",timeout=3) as response:
                period=json.load(response)["weekly"]
            receipt=Receipt("W",period,"HTTP-test",7,5,900,50000)
            request=Request(base+"/v1/receipt",data=json.dumps({"code":receipt.code()}).encode(),
                            headers={"Content-Type":"application/json"})
            with urlopen(request,timeout=3) as response:
                self.assertTrue(json.load(response)["accepted"])
            with urlopen(base+f"/v1/leaderboard?kind=W&period={period}",timeout=3) as response:
                result=json.load(response)
                self.assertFalse(result["verified"])
                self.assertEqual(result["entries"][0]["alias"],receipt.alias)
            for body,expected in ((b'{}',400),(b'{"code":"bad"}',400),(b'x'*600,413)):
                with self.assertRaises(HTTPError) as error:
                    urlopen(Request(base+"/v1/receipt",data=body,headers={"Content-Type":"application/json"}),timeout=3)
                self.assertEqual(error.exception.code,expected)
        finally:
            service.shutdown(); service.server_close(); thread.join(timeout=3)

if __name__=="__main__":
    unittest.main()
