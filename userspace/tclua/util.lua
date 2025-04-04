function reg(train, loc)
   tc.bind(train)
   tc.locate(loc)
end

function route(train, loc, offset)
   tc.bind(train)
   tc.ctl("route", loc, offset)
end

function go(train, speed)
   tc.bind(train)
   tc.ctl("speed", speed)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()
end

function unreg(train)
   tc.bind(train)
   tc.ctl("remove")
end
