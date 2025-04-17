function s1() 
   tc.bind(55)
   tc.locate("EN4")
   tc.ctl("speed", 11)
   tc.ctl("route", "C10", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()

   tc.bind(54)
   tc.locate("EN5")
   tc.ctl("speed", 11)
   tc.ctl("route", "B13", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()
end

function s2()
   tc.bind(55)
   tc.ctl("speed", 11)
   tc.ctl("route", "E6", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()

   tc.bind(54)
   tc.ctl("speed", 11)
   tc.ctl("route", "A3", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()
end

function s3()
   tc.bind(55)
   tc.ctl("speed", 11)
   tc.ctl("route", "B1", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()

   tc.bind(54)
   tc.ctl("speed", 11)
   tc.ctl("route", "E7", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()
end

function s4()
   tc.bind(55)
   tc.ctl("speed", 11)
   tc.ctl("route", "E8", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()

   tc.bind(54)
   tc.ctl("speed", 11)
   tc.ctl("route", "A11", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()
end

function s5()
   tc.bind(55)
   tc.ctl("speed", 11)
   tc.ctl("route", "D14", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()

   tc.bind(54)
   tc.ctl("speed", 11)
   tc.ctl("route", "E11", 0)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()
end

function ran()
   tc.bind(55)
   tc.ctl("speed", 11)
   tc.ctl("route", "random", 0)

   tc.bind(54)
   tc.ctl("speed", 11)
   tc.ctl("route", "random", 0)
end

function rgo()
   tc.bind(55)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()

   tc.bind(54)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()
end
