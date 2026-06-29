//---------------------------------------------------------------------------

#ifndef STRINTFLOAT_H
#define STRINTFLOAT_H
//---------------------------------------------------------------------------

#include <stdint.h>

#if __cplusplus < 201103L
#define nullptr 0
#endif

char *m_ltoa(char *endp,long val);              // long to char
char *m_ftoa(char *endp,float val);		// float to char format 99999.000
char *m_ftoa_nz(char *endp,float val);		// float to char with minimal zeroz
char *m_FloatToStr(char *str,float val);	// str must be >14 sym len (minimal zeros) fill from begin to end
long m_atol(const char *nptr, const char **endptr = nullptr);    // str to long (second argum can be NULL)
float m_atof(const char *nptr, const char **endptr);   // str to float (second argum can be NULL)
float ConvertMMtoM_sm(long mm);     		// millimeters to meters format (12.3) float

char *m_btoh(char *buf2len,unsigned char val);	//convert val to hex into buf[0],buf[1] NON ZERRO STRING


char *byteToHex(char *buf3len,unsigned char val);
char *bytesToHex(char *bufResult, int sizeResult, const unsigned char *bytes, int sizeBytes);
char *bytesToHex(char *bufResult, int sizeResult, const char *bytes, int sizeBytes);
char *numberToString_r(char *buf12len, long val); //convert long to char and save it at start of buf.
char *numberToHex_r(char *buf9len, unsigned long val); //convert long to char and save it at start of buf.
long stringToNumber(const char *str);
uint32_t hexToNumber(const char *str);


int fastSqrt(unsigned x);
char *m_intToString(char *buf, long val);

unsigned char hexToByte(const char *hex2);

#endif
