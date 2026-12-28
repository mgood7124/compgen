; CGVM assembly example: calculate (19 + 23) and halt with 42 on stack
.entry start
start:
    CONST_I32 19
    CONST_I32 23
    ADD
    HALT
