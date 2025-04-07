tc.bind(77)
tc.locate("E7")
tc.ctl("speed", 8)

tc.bind(54)
tc.locate("EN5")
tc.ctl("speed", 11)

tc.bind(77)
tc.seq(CO_CALL, ResumeSequence)
tc.submit()

tc.bind(54)
tc.seq(CO_CALL, ResumeSequence)
tc.submit()
