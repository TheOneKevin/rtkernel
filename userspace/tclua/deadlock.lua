tc.bind(54)
tc.locate("EN5")
tc.ctl("speed", 8)
tc.ctl("route", "A12", 0)

-- tc.bind(55)
-- tc.locate("E7")

tc.bind(55)
tc.locate("B7")
tc.ctl("speed", 11)
tc.ctl("route", "A2", 0)

tc.bind(54)
tc.seq(CO_CALL, ResumeSequence)
tc.submit()

tc.bind(55)
tc.seq(CO_CALL, ResumeSequence)
tc.submit()
