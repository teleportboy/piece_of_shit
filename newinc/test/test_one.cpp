#include <stdio.h>
extern void TESTFN(void);
int testFails = 0;
int main(void){ TESTFN(); printf(testFails ? "FAIL: %d\n" : "ALL PASS\n", testFails); return testFails; }
