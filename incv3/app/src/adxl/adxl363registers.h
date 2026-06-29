#ifndef ADXL363REGISTERS_H
#define ADXL363REGISTERS_H



enum AdxlRegisters {
    AR_DEVID_AD         = 0x00,     //  DEVID_AD        0xAD
    AR_DEVID_MST        = 0x01,     //  DEVID_MST       0x1D
    AR_DEVID            = 0x02,     //  DEVID           0xF3
    AR_REVID            = 0x03,     //  REVID           0x01
    AR_XDATA            = 0x08,     //  XDATA           0x00    8-bit(MSB)
    AR_YDATA            = 0x09,     //  YDATA           0x00    8-bit(MSB)
    AR_ZDATA            = 0x0A,     //  ZDATA           0x00    8-bit(MSB)
    AR_STATUS           = 0x0B,     //  STATUS:         0x40    ERR_USER_REGS[7] AWAKE[6] INACT[5] ACT[4] FIFO_OVERRUN[3] FIFO_WATERMARK[2] FIFO_READY[1] DATA_READY[0]
    AR_FIFO_ENTRIES_L   = 0x0C,     //  FIFO_ENTRIES_L  0x00
    AR_FIFO_ENTRIES_H   = 0x0D,     //  FIFO_ENTRIES_H  0x00    FIFO_ENTRIES_H[1:0]
    AR_XDATA_L          = 0x0E,     //  XDATA_L         0x00
    AR_XDATA_H          = 0x0F,     //  XDATA_H         0x00    SignX[4:7] XDATA_H[0:3]
    AR_YDATA_L          = 0x10,     //  YDATA_L         0x00
    AR_YDATA_H          = 0x11,     //  YDATA_H         0x00    SignX[4:7] YDATA_H[0:3]
    AR_ZDATA_L          = 0x12,     //  ZDATA_L         0x00
    AR_ZDATA_H          = 0x13,     //  ZDATA_H         0x00    SignX[4:7] ZDATA_H[0:3]
    AR_TEMP_L           = 0x14,     //  TEMP_L          0x00
    AR_TEMP_H           = 0x15,     //  TEMP_H          0x00    SignT[4:7] TEMP_H[0:3]
    AR_ADC_DATA_L       = 0x16,     //  ADC_DATA_L      0x00
    AR_ADC_DATA_H       = 0x17,     //  ADC_DATA_H      0x00    SignA[4:7] ADC_DATA_H[0:2]
    AR_SOFT_RESET       = 0x1F,     //  SOFT_RESET      0x00
    AR_THRESH_ACT_L     = 0x20,     //  THRESH_ACT_L    0x00
    AR_THRESH_ACT_H     = 0x21,     //  THRESH_ACT_H    0x00    THRESH_ACT_H[0:2]
    AR_TIME_ACT         = 0x22,     //  TIME_ACT        0x00
    AR_THRESH_INACT_L   = 0x23,     //  THRESH_INACT_L  0x00
    AR_THRESH_INACT_H   = 0x24,     //  THRESH_INACT_H  0x00    THRESH_INACT_H[0:2]
    AR_TIME_INACT_L     = 0x25,     //  TIME_INACT_L    0x00
    AR_TIME_INACT_H     = 0x26,     //  TIME_INACT_H    0x00
    AR_ACT_INACT_CTL    = 0x27,     //  ACT_INACT_CTL   0x00    LINKLOOP[4:5] INACT_REF[3] INACT_EN[2] ACT_REF[1] ACT_EN[0]
    AR_FIFO_CONTROL     = 0x28,     //  FIFO_CONTROL    0x00    AH[3] FIFO_TEMP[2] FIFO_MODE[0:1]
    AR_FIFO_SAMPLES     = 0x29,     //  FIFO_SAMPLES    0x80
    AR_INTMAP1          = 0x2A,     //  INTMAP1         0x00    INT_LOW[7] AWAKE[6] INACT[5] ACT[4] FIFO_OVERRUN[3] FIFO_WATERMARK[2] FIFO_READY[1] DATA_READY[0]
    AR_INTMAP2          = 0x2B,     //  INTMAP2         0x00    INT_LOW[7] AWAKE[6] INACT[5] ACT[4] FIFO_OVERRUN[3] FIFO_WATERMARK[2] FIFO_READY[1] DATA_READY[0]
    AR_FILTER_CTL       = 0x2C,     //  FILTER_CTL      0x13    RANGE[6:7] RES[5] HALF_BW[4] EXT_SAMPLE[3] ODR[0:2]
    AR_POWER_CTL        = 0x2D,     //  POWER_CTL       0x00    ADC_EN[7] EXT_CLK[6] LOW_NOISE[4:5] WAKEUP AUTOSLEEP MEASURE[0:1]
    AR_SELF_TEST        = 0x2E,     //  SELF_TEST       0x00    ST[0]
};
//////////////////////////////////////////////////////////////////////////
enum AdxlCmd {
    CmdWrite    = 0x0a,
    CmdRead     = 0x0b,
    CmdReadFifo = 0x0d,
};

// ReadWrite:
//  CS-down
//  CMD(read or write)
//  address_byte
//  data_byte....
//  CS_UP
// ReadFifo:
//  CS-down
//  CMDReadFifo
//  dataByteLo, dataByteHi, ....
//  CS-up

//////////////////////////////////////////////////////////////////////////


enum AdxlRange {
    adxlr_2g = 0x00 << 6,
    adxlr_4g = 0x01 << 6,
    adxlr_8g = 0x02 << 6,
};
//////////////////////////////////////////////////////////////////////////

/*
 * Output Data Rate. Selects the ODR and configures internal filters to a
 * bandwidth of 1/2 or 1/4 the selected ODR, depending on the HALF_BW bit
 * setting
 */
enum AdxlOdr {
    adxl_odr_12_5 = 0x00,  // 12.5Hz
    adxl_odr_25  = 0x01,    // 25Hz
    adxl_odr_50  = 0x02,    // 50Hz
    adxl_odr_100 = 0x03,   // 100Hz
    adxl_odr_200 = 0x04,   // 200Hz
    adxl_odr_400 = 0x07    // 400Hz
};

/*
 * Halved Bandwidth. Additional information is provided in the Antialiasing
 * section. 0x1 1 = the bandwidth of the antialiasing filters is set to 1/4 the
 * output data rate (ODR) for more conservative filtering. 0 = the bandwidth of
 * the filters is set to 1/2 the ODR for a wider bandwidth
 */
enum AdxlHalfBandwidth {
    adxl_bw_0 = 0 << 4,
    adxl_bw_1 = 1 << 4,
};
//////////////////////////////////////////////////////////////////////////

constexpr inline AdxlOdr adxlOdrConvert(int freq)
{
    return freq < 20 ? adxl_odr_12_5 : freq < 37 ? adxl_odr_25 : freq < 75 ? adxl_odr_50 : freq < 150 ? adxl_odr_100 : freq < 300 ? adxl_odr_200 : adxl_odr_400;
}

constexpr inline AdxlRange adxlRangeConvert(int maxG)
{
    return maxG <= 2 ? adxlr_2g : maxG <= 4 ? adxlr_4g : adxlr_8g;
}


#endif // ADXL363REGISTERS_H
