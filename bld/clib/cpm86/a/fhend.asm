;****************************************************************************
;
;                            Open Watcom Project
;
; Copyright (c) 2002-2026 The Open Watcom Contributors. All Rights Reserved.
;
;  ========================================================================
;
;    This file contains Original Code and/or Modifications of Original
;    Code as defined in and that are subject to the Sybase Open Watcom
;    Public License version 1.0 (the 'License'). You may not use this file
;    except in compliance with the License. BY USING THIS file YOU AGREE TO
;    ALL TERMS AND CONDITIONS OF THE LICENSE. A copy of the License is
;    provided with the Original Code and Modifications, and is also
;    available at www.sybase.com/developer/opensource.
;
;  ========================================================================
;
; Description:  End-of-far-data sentinel placed after all FAR_DATA / FAR_BSS
;               segments in the CP/M-86 Extra group (compact/large/huge).
;
;****************************************************************************

        .8086

FAR_DATA segment para public 'FAR_DATA'
FAR_DATA ends

FAR_BSS  segment para public 'FAR_BSS'
FAR_BSS  ends

FAR_END  segment para public 'FAR_END'
        public  "C", __cpm86_fh_data_end_marker
__cpm86_fh_data_end_marker db 0
FAR_END  ends

        end
