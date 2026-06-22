#ifdef __BORLANDC__
#ifdef __BORLANDC__
#pragma hdrstop
#endif
#endif

#include "StrIntFloat.h"
#include <string.h>

char *m_ltoa(char *endp,long val)
{
    char *cp=endp;
    long sval;

	if(val>0)sval=val;else sval=-val;

	if (sval < 10) { /* many numbers are 1 digit */
        *--cp = static_cast<char>(sval+'0');
		if(val<0)*--cp='-';
		return cp;
	}


	do {
		*--cp = (sval % 10)+'0';
		sval /= 10;
	}while (sval != 0);

	if(val<0)*--cp='-';

	return cp;
}

char *m_ftoa(char *endp,float val)
{
    char *cp=endp;
	float sval;
	long s_int;
	float osval;
	if(val>0)sval=val;else sval=-val;
    s_int=static_cast<int>(sval);
	osval=sval-s_int;

	*(cp-3)=*(cp-2)='0';

    m_ltoa(cp,static_cast<int>(osval*1000+0.5f));
	cp-=3;
	*--cp='.';
	cp=m_ltoa(cp,s_int);

	if(val<0)*--cp='-';

	return cp;
}


char *m_ftoa_nz(char *endp,float val)
{
	char *cp=m_ftoa(endp,val);
	while(endp>cp && (*--endp=='0')) *endp=0;
	if(*endp=='.') *endp=0;
	return cp;
}




long m_atol(const char *nptr,const char **endptr)
{
	const char *s = nptr;
	unsigned long acc;
	unsigned char c;
	unsigned long cutoff;
	int neg = 0, any, cutlim;
    unsigned long base=10;

	/*
	 * Skip white space and pick up leading +/- sign if any.
	 * If base is 0, allow 0x for hex and 0 for octal, else
	 * assume decimal; if base is already 16, allow 0x.
	 */
	do {
        c = static_cast<unsigned char>(*s++);
    } while (c==' ' || c=='\t');
	if (c == '-') {
		neg = 1;
        c = static_cast<unsigned char>(*s++);
	} else if (c == '+')
        c = static_cast<unsigned char>(*s++);

	/*
	 * Compute the cutoff value between legal numbers and illegal
	 * numbers.  That is the largest legal value, divided by the
	 * base.  An input number that is greater than this value, if
	 * followed by a legal input character, is too big.  One that
	 * is equal to this value may be valid or not; the limit
	 * between valid and invalid numbers is then based on the last
	 * digit.  For instance, if the range for longs is
	 * [-2147483648..2147483647] and the input base is 10,
	 * cutoff will be set to 214748364 and cutlim to either
	 * 7 (neg==0) or 8 (neg==1), meaning that if we have accumulated
	 * a value > 214748364, or equal but the next digit is > 7 (or 8),
	 * the number is too big, and we will return a range error.
	 *
	 * Set any if any `digits' consumed; make it negative to indicate
	 * overflow.
	 */
#ifdef __IAR_SYSTEMS_ICC__
#pragma diag_suppress=Pa109
#endif
    //cutoff = neg ? -(unsigned long)-2147483648 : 2147483647;
    cutoff = neg ? 2147483648u : 2147483647;
#ifdef __IAR_SYSTEMS_ICC__
#pragma diag_default=Pa109
#endif
    cutlim = static_cast<int>(cutoff % base);
    cutoff /= static_cast<unsigned long>(base);
    for (acc = 0, any = 0;; c = static_cast<unsigned char>(*s++)) {
		if (c<32)break;
		if (c>='0' && c<='9')c -= '0';
		else break;
		if (c >= base)break;
		if (any < 0 || acc > cutoff || (acc == cutoff && c > cutlim))
			any = -1;
		else {
			any = 1;
			acc *= base;
			acc += c;
		}
	}
	if (any < 0) {
        //acc = neg ? -2147483648 : 2147483647;
        acc = neg ? 2147483648u : 2147483647;
		//errno = ERANGE;
	} else if (neg)
#ifdef __IAR_SYSTEMS_ICC__
#pragma diag_suppress=Pa109
#endif
		acc = -acc;
#ifdef __IAR_SYSTEMS_ICC__
#pragma diag_default=Pa109     
#endif
    if (endptr != nullptr)
        *endptr = (any ? s - 1 : nptr);
    return static_cast<long>(acc);
}


float m_atof(const char *nptr,const char **endptr)
{
    const char *sp;
	float n=m_atol(nptr,&sp);
	if(endptr)*endptr=sp;
	if(*sp=='.'){
        const char *ee;
		long ost=m_atol(sp+1,&ee);
		int dig=ee-sp-1;
		if(n<0 || *nptr=='-')ost=-ost;
		if(endptr)*endptr=ee;
		if(dig>0){
			switch(dig){
              case 1:n+=ost/10.0f;break;
              case 2:n+=ost/100.0f;break;
              case 3:n+=ost/1000.0f;break;
              case 4:n+=ost/10000.0f;break;
              case 5:n+=ost/100000.0f;break;
              case 6:n+=ost/1000000.0f;break;
              case 7:n+=ost/10000000.0f;break;
              case 8:n+=ost/100000000.0f;break;
              case 9:n+=ost/1000000000.0f;break;
			  default:break;
			}
		}
	}
	return n;
}

char *m_FloatToStr(char *str,float val)//str must be >14 sym len
{
	char *res,*beg=str;
	*(str+14)=0;
	res=m_ftoa_nz(str+14,val);
	while((*beg++=*res++)!=0);
	return str;
}

float ConvertMMtoM_sm(long mm)
{
    if(mm>0)return ((mm+50)/100)/10.0f;
    else return ((mm-50)/100)/10.0f;

}


//const char HEX_VALUES[17]="0123456789ABCDEF";
char *m_btoh(char *buf2len, unsigned char val)
{
    buf2len[0] = val >= 0xA0 ? 'A' + (val>>4) - 0xA : '0' + (val>>4);
    buf2len[1] = (val&0xF) >= 0xA ? 'A' + (val&0xF) - 0xA : '0' + (val&0xF);

    //buf2len[0] = HEX_VALUES[(val>>4)&0x0f];
    //buf2len[1] = HEX_VALUES[val&0x0f];
    return buf2len;
}

static char nullString[]={0};
char *bytesToHex(char *bufResult, int sizeResult, const unsigned char *bytes, int sizeBytes)
{
    if(!bufResult || sizeResult<3)
        return nullString;
    if(!bytes){
        *bufResult=0;
        return bufResult;
    }
    char *buf = bufResult;

    for(;sizeBytes && sizeResult>3; sizeResult-=2, --sizeBytes){
        m_btoh(buf, *bytes++);
        buf+=2;
    }
    *buf=0;
    return bufResult;
}




char *numberToString_r(char *buf12len, long val)
{
    char buf[16];
    buf[15] = 0;
    strncpy(buf12len,m_ltoa(buf+15,val),13);
    return buf12len;
}

long stringToNumber(const char *str)
{
    return m_atol(str, nullptr);
}

static inline int convertHexDigitToNumber(char val)
{
    return (val>='0' && val<='9')
            ? val-'0' :
              (val>='A' && val<='F')
              ? val-'A'+10 :
                (val>='a' && val<='f')
                ? val-'a'+10 :
                  -1;
}

unsigned char hexToByte(const char *hex2)
{
    return static_cast<unsigned char>((convertHexDigitToNumber(hex2[0]) << 4) | convertHexDigitToNumber(hex2[1]));
}


uint32_t hexToNumber(const char *str)
{
    if(!str || !*str)
        return 0;
    uint32_t value = 0;
    for(;*str && str[1];str+=2){
        char h1 = *str;
        char h2 = str[1];
        unsigned int v = (static_cast<unsigned int>(convertHexDigitToNumber(h1)) << 4) | static_cast<unsigned int>(convertHexDigitToNumber(h2));
        if(v>0xff)
            break;
        value = (value << 8) | static_cast<unsigned char>(v);
    }
    return value;
}

char *numberToHex_r(char *buf9len, unsigned long val)
{
    if(val < 0x100){
        m_btoh(buf9len,static_cast<unsigned char>(val));
        buf9len[2] = 0;
    }else if(val < 0x10000){
        m_btoh(buf9len,static_cast<unsigned char>(val >> 8));
        m_btoh(buf9len+2,val & 0xff);
        buf9len[4] = 0;
    }else if(val < 0x1000000){
        m_btoh(buf9len,static_cast<unsigned char>(val >> 16));
        m_btoh(buf9len+2,(val>>8) & 0xff);
        m_btoh(buf9len+4,val & 0xff);
        buf9len[6] = 0;
    }else{
        m_btoh(buf9len,val >> 24);
        m_btoh(buf9len+2,(val>>16) & 0xff);
        m_btoh(buf9len+4,(val>>8) & 0xff);
        m_btoh(buf9len+6,val & 0xff);
        buf9len[8] = 0;
    }
    return buf9len;
}


char *bytesToHex(char *bufResult, int sizeResult, const char *bytes, int sizeBytes)
{
    return bytesToHex(bufResult,sizeResult,reinterpret_cast<const unsigned char*>(bytes),sizeBytes);
}



int fastSqrt(unsigned x)
{
    unsigned m, y, b;
    m = 0x40000000;
    y = 0;
    while(m != 0) {              // Do 16 times.
        b = y | m;
        y = y >> 1;
        if (x >= b) { x = x - b;  y = y | m; }
        m = m >> 2;
    }
    return static_cast<int>(y);
}


char *m_intToString(char *buf, long val)
{
    char tmp[16];
    tmp[15]=0;
    strncpy(buf,m_ltoa(tmp+15,val),16);
    return buf;
}


char *byteToHex(char *buf3len, unsigned char val)
{
    m_btoh(buf3len,val);
    buf3len[2] = 0;
    return buf3len;
}

