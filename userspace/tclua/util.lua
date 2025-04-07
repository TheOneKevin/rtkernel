function register(train, loc, speed)
   tc.bind(train)
   tc.locate(loc)
   tc.ctl("speed", speed)
end

function route(train, loc, offset, speed)
   tc.bind(77)
   tc.ctl("speed", speed)
   tc.ctl("route", loc, offset)
end

function go(train)
   tc.bind(train)
   tc.seq(CO_CALL, ResumeSequence)
   tc.submit()
end

function unregister(train)
   tc.bind(train)
   tc.ctl("remove")
end
