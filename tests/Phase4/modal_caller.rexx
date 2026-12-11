/* Start while a secondary window is open; it should finish after that closes. */
OPTIONS RESULTS
ADDRESS ITIDY
'GETSTATUS'
IF RC ~= 0 THEN EXIT 10
IF RESULT ~= 'IDLE' THEN EXIT 11
SAY 'Modal request completed'
EXIT 0
