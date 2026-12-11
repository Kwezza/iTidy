/* The coordinator releases two workers at the registration boundary. */
IF SHOW('P', 'ITIDY.PHASE4.BARRIER') THEN EXIT 10
IF SHOW('P', 'ITIDY.PHASE4RACE') THEN EXIT 11
ADDRESS COMMAND 'RAM:Phase4/host_harness COORDINATE'
saved_rc = RC
IF saved_rc ~= 0 THEN EXIT 12
IF SHOW('P', 'ITIDY.PHASE4.BARRIER') THEN EXIT 13
IF SHOW('P', 'ITIDY.PHASE4RACE') THEN EXIT 14
SAY 'Synchronized registration and cleanup passed'
EXIT 0
