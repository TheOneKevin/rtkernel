function s1()
   tc.bind(54)
   tc.locate("EN5")
   tc.ctl("speed", 11)
   tc.ctl("route", "C9", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()
end

function s2()
   tc.bind(54)
   tc.ctl("speed", 11)
   tc.ctl("route", "D1", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()
end

function s3()
   tc.bind(54)
   tc.ctl("speed", 11)
   tc.ctl("route", "C11", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()
end

function s4()
   tc.bind(54)
   tc.ctl("speed", 11)
   tc.ctl("route", "A2", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()
end
