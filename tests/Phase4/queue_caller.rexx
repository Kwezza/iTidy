/* Start three independent callers in order: FIRST, SECOND, THIRD. */
PARSE ARG which
OPTIONS RESULTS
ADDRESS ITIDY.PHASE4QUEUE
'QUEUE'
reply_rc = RC
IF which = 'FIRST' THEN DO
    IF reply_rc ~= 0 THEN EXIT 10
    IF RESULT ~= 'OK' THEN EXIT 11
END
ELSE DO
    IF reply_rc ~= 21 THEN EXIT 12
END
SAY which 'queue reply passed'
EXIT 0
