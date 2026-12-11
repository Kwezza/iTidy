/* Only run from a RAM:Phase4 staging directory with no existing cycle host. */
OPTIONS RESULTS
port = 'ITIDY.PHASE4CYCLE'
IF SHOW('P', port) THEN EXIT 10
PARSE ARG measured
IF measured = '' THEN measured = 30
IF DATATYPE(measured, 'W') = 0 | measured < 1 THEN EXIT 23
DO cycle = 0 TO measured
    ADDRESS COMMAND 'Run >NIL: RAM:Phase4/iTidy2 PORT=ITIDY.PHASE4CYCLE'
    IF RC ~= 0 THEN EXIT 11
    DO attempt = 1 TO 20
        IF SHOW('P', port) THEN LEAVE
        ADDRESS COMMAND 'WAIT 1'
        IF RC ~= 0 THEN EXIT 12
    END
    IF ~SHOW('P', port) THEN EXIT 13
    ADDRESS VALUE port
    'GETRESULT'
    IF RC ~= 0 THEN EXIT 14
    IF RESULT ~= 'STATUS=NONE' THEN EXIT 15
    'QUIT'
    IF RC ~= 0 THEN EXIT 16
    IF RESULT ~= 'OK' THEN EXIT 17
    DO attempt = 1 TO 20
        IF ~SHOW('P', port) THEN LEAVE
        ADDRESS COMMAND 'WAIT 1'
        IF RC ~= 0 THEN EXIT 18
    END
    IF SHOW('P', port) THEN EXIT 19
    ADDRESS COMMAND 'WAIT 1'
    IF RC ~= 0 THEN EXIT 20
    IF cycle = 0 THEN DO
        ADDRESS COMMAND 'RAM:Phase4/memory_probe SAVE'
        IF RC ~= 0 THEN EXIT 21
    END
    ELSE DO
        SAY 'Cycle' cycle
        ADDRESS COMMAND 'RAM:Phase4/memory_probe SAMPLE'
        IF RC ~= 0 THEN EXIT 24
    END
END
ADDRESS COMMAND 'RAM:Phase4/memory_probe CHECK'
IF RC ~= 0 THEN EXIT 22
SAY measured 'measured start/stop cycles passed'
EXIT 0
