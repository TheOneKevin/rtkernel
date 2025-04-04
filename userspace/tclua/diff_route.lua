tc.bind(77)
tc.locate("EN4")
tc.ctl("speed", 11)
tc.ctl("route", "E14", 0)

tc.bind(54)
tc.locate("A16")
tc.ctl("speed", 8)
tc.ctl("route", "C8", 0)

tc.bind(77)
tc.seq(CO_CALL, ResumeSequence)
tc.submit()

tc.bind(54)
tc.seq(CO_CALL, ResumeSequence)
tc.submit()
