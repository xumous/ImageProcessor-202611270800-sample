;
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
=
;
xu_defs
.
inc — — 光影工坊 XuVision Studio · v16 纯汇编版全局定义;
作者：徐某;
这一份只有常量、结构偏移和几个宏。徐某把“ 数字” 集中在这里，任何模块都;
不许自己另起炉灶；改一处，全工程一起动，这是汇编里防止偏移错位的命根子。
;
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
==
=

;
--
--
--
--
--
图像容器 XuImage（24 字节，引用计数由 Interlocked 维护）
--
--
--
--
--
IMG_W EQU
0 ;
int 宽度，徐某保证至少
1
IMG_H EQU
4 ;
int 高度
IMG_PX EQU
8 ;
ptr
0xAARRGGBB
像素数组，行优先
IMG_REFS EQU
16 ;
int 引用计数
IMG_SIZE EQU
24 ;
结构体大小;
--
--
--
--
--
直方图 XuHistogram（四条
256
桶
+
最大值）
--
--
--
--
--
HIST_R EQU
0 ;
int red[256]
HIST_G EQU
1024 ;
int green[256]
HIST_B EQU
2048 ;
int blue[256]
HIST_L EQU
3072 ;
int luma[256]
HIST_MAX EQU
4096 ;
int maxCount;
--
--
--
--
--
人脸矩形 XuRect
--
--
--
--
--
RECT_X EQU
0
RECT_Y EQU
4
RECT_W EQU
8
RECT_H EQU
12
RECT_EMPTY EQU
16

;
--
--
--
--
--
参数表：数值区
256
个 double（索引见 P_* ）
--
--
--
--
--
PARAM_NUMS EQU
256
NUM_BYTES EQU
2048

;
字符串区（宽字符，定长）
PSTR_COLORSPACE EQU
2048 ;
wchar [32]
64
字节
PSTR_FILM EQU
2112 ;
wchar [64]
128
字节
PSTR_PRINT EQU
2240 ;
wchar [64]
128
字节
PSTR_WMTEXT EQU
2368 ;
wchar [256]
512
字节
PSTR_WMFONT EQU
2880 ;
wchar [64]
128
字节
PSTR_WMIMAGE EQU
3008 ;
wchar [1024]
2048
字节
PSTR_EXFMT EQU
5056 ;
wchar [16]
32
字节
PSTR_EXPATTERN EQU
5088 ;
wchar [128]
256
字节;
曲线区：每条 XuCurve = count(4) + pad(4) + x[16] * 8 + y[16] * 8 = 264 字节
CUR_COUNT EQU
0
CUR_X EQU
8
CUR_Y EQU
136
CUR_SIZE EQU
264
CURVE_RGB EQU
5344
CURVE_RED EQU(CURVE_RGB + CUR_SIZE)
CURVE_GREEN EQU(CURVE_RED + CUR_SIZE)
CURVE_BLUE EQU(CURVE_GREEN + CUR_SIZE)
PARAMS_SIZE EQU(CURVE_BLUE + CUR_SIZE);
6400
字节整;
--
--
--
--
--
参数索引（数值区下标；乘
8
得字节偏移）
--
--
--
--
--
P_QUARTER EQU
0
P_STRAIGHTEN EQU
1
P_FLIPH EQU
2
P_FLIPV EQU
3
P_CROPEN EQU
4
P_CROPX EQU
5
P_CROPY EQU
6
P_CROPW EQU
7
P_CROPH EQU
8
P_RESIZEEN EQU
9
P_RESIZEW EQU
10
P_RESIZEH EQU
11
P_RESIZEKEEP EQU
12
P_TEMP EQU
13
P_TINT EQU
14
P_WBEN EQU
15
P_WBSR EQU
16
P_WBSG EQU
17
P_WBSB EQU
18
P_EXPOSURE EQU
19
P_CONTRAST EQU
20
P_HIGHLIGHTS EQU
21
P_SHADOWS EQU
22
P_WHITES EQU
23
P_BLACKS EQU
24
P_BRIGHTNESS EQU
25
P_GAMMA EQU
26
P_BLACKPOINT EQU
27
P_WHITEPOINT EQU
28
P_CURVEEN EQU
29
P_SAT EQU
30
P_VIB EQU
31
P_HUE EQU
32
P_CBSR EQU
33
P_CBSG EQU
34
P_CBSB EQU
35
P_CBMR EQU
36
P_CBMG EQU
37
P_CBMB EQU
38
P_CBHR EQU
39
P_CBHG EQU
40
P_CBHB EQU
41
P_SPLITEN EQU
42
P_SPLITSH EQU
43
P_SPLITSS EQU
44
P_SPLITHH EQU
45
P_SPLITHS EQU
46
P_SPLITBAL EQU
47
P_HSL EQU
48 ;
48
+
band*
3
+
{0 hue,1 sat,2 lum}
P_CLARITY EQU
72
P_DEHAZE EQU
73
P_TEXTURE EQU
74
P_SHARPEN EQU
75
P_SHARPENR EQU
76
P_SHARPENT EQU
77
P_DENOISEL EQU
78
P_DENOISEC EQU
79
P_FILMSTR EQU
80
P_FILMEXP EQU
81
P_AUTOEXP EQU
82
P_PRINTEXP EQU
83
P_PRINTY EQU
84
P_PRINTM EQU
85
P_PREFLASH EQU
86
P_GRAINEN EQU
87
P_GRAINAMT EQU
88
P_GRAINSIZE EQU
89
P_GRAINROUGH EQU
90
P_GRAINCOLOR EQU
91
P_HALEN EQU
92
P_HALAMT EQU
93
P_HALSCALE EQU
94
P_HALPROT EQU
95
P_GLAREEN EQU
96
P_GLAREAMT EQU
97
P_GLAARETHR EQU
98
P_DIFFEN EQU
99
P_DIFFTYPE EQU
100
P_DIFFSTR EQU
101
P_CMASKEN EQU
102
P_CMASKHI EQU
103
P_CMASKSH EQU
104
P_SCENEEN EQU
105
P_SCENEHI EQU
106
P_SCENESH EQU
107
P_SCENEROLL EQU
108
P_LENSBLUR EQU
109
P_EDR EQU
110
P_VIGEN EQU
111
P_VIGAMT EQU
112
P_VIGMID EQU
113
P_VIGFEATHER EQU
114
P_EFFECT EQU
115
P_EFFAMT EQU
116
P_EFFRAD EQU
117
P_EFFANGLE EQU
118
P_POSTER EQU
119
P_THRESH EQU
120
P_THRESHAD EQU
121
P_SOBELOV EQU
122
P_PIXELSIZE EQU
123
P_DUOSH EQU
124
P_DUOHI EQU
125
P_SOFTGLOW EQU
126
P_CVEN EQU
127
P_CVGRAY EQU
128
P_GWR EQU
129
P_GWG EQU
130
P_GWB EQU
131
P_MEANRAD EQU
132
P_CVGAMMA EQU
133
P_CVTONE EQU
134
P_CVPARAM EQU
135
P_FACEDET EQU
136
P_FACEENH EQU
137
P_WMEN EQU
138
P_WMSIZE EQU
139
P_WMCOLOR EQU
140
P_WMOPACITY EQU
141
P_WMPOS EQU
142
P_WMROT EQU
143
P_WMMARGIN EQU
144
P_WMTILE EQU
145
P_WMIMGSCALE EQU
146
P_EXQUAL EQU
147
P_EXMETA EQU
148

;
--
--
--
--
--
设置 XuSettings（独立结构，INI 持久化）
--
--
--
--
--
SET_THEME EQU
0
SET_GLASS EQU
4
SET_PREVIEW EQU
8
SET_THREADS EQU
12
SET_UNDO EQU
16
SET_EXPORTQ EQU
20
SET_WINW EQU
24
SET_WINH EQU
28
SET_RECENTCNT EQU
32
SET_EXPORTDIR EQU
64 ;
wchar [1024]
2048
字节
SET_EXFMT EQU
2112 ;
wchar [16]
32
字节
SET_RECENT EQU
2144 ;
wchar [12]
[1024]
=
24576
字节
SET_SIZE EQU
26720

;
--
--
--
--
--
主题色表下标
--
--
--
--
--
THEME_COUNT EQU
8

;
--
--
--
--
--
浮点常量（每个模块各得一份私有副本，链接不冲突）
--
--
--
--
--
.
const
align
8
xu_zero REAL8
0.0
xu_one REAL8
1.0
xu_two REAL8
2.0
xu_half REAL8
0.5
xu_255 REAL8
255.0
xu_inv255 REAL8
0.0039215686274509803
xu_pi REAL8
3.14159265358979323846
xu_2pi REAL8
6.28318530717958647692
xu_deg2rad REAL8
0.017453292519943295
xu_rad2deg REAL8
57.29577951308232
xu_ln2 REAL8
0.69314718055994530942
xu_log2e REAL8
1.44269504088896340736
xu_eps REAL8
1.0e-9

;
--
--
--
--
--
宏：函数序言
/
收尾（统一保存
8
个非易失寄存器）
--
--
--
--
--
;
约定：进入函数时 rsp ≡
8
(mod
16
)
；压
8
个寄存器后仍 ≡
8；
;
再减 (
0x38
+
extra
)
，extra 为
16
的倍数，则 rsp ≡
0，可安全
call。
XENTER MACRO
extra
LOCAL pr1, pr2
push rbx
push rbp
push rsi
push rdi
push r12
push r13
push r14
push r15
mov rax, (
38h
+
extra
) ;

需要的局部空间
pr1:
cmp

rax
,
1000h ;
每次探一页，触发守护页增长
jb pr2
sub rsp,
1000h
or   qword ptr[rsp],
0
sub rax,
1000h
jmp pr1

pr2 :
sub

rsp
,
rax
or   qword ptr[rsp],
0
ENDM

XLEAVE MACRO
extra
add rsp, (
38h
+
extra
)
pop r15
pop r14
pop r13
pop r12
pop rdi
pop rsi
pop rbp
pop rbx
ret
ENDM;
--
--
--
--
--
宏：把 double 钳制到[0, 1]
--
--
--
--
--
;
用法：CLAMP01 xmmReg
CLAMP01 MACRO
reg
LOCAL ok
xorpd xmm7, xmm7;
0.0
maxsd reg, xmm7;
下界
0
movsd xmm7, qword ptr[xu_one];
1.0
minsd reg, xmm7;
上界
1
ok :
ENDM

;
--
--
--
--
--
宏：arith 转字节（xmm
->
eax），钳制并四舍五入
--
--
--
--
--
;
用法：DTOB xmmReg
DTOB MACRO
reg
LOCAL neg, done
xorpd xmm6, xmm6;
0.0
comisd reg, xmm6;
与
0
比较
jb neg;
负数直接取
0
movsd xmm6, qword ptr[xu_255];
255.0
comisd reg, xmm6;
与
255
比较
jbe done;
范围内
movsd reg, xmm6;
超过则钳到
255
done :
addsd

reg
,
qword ptr[xu_half];
四舍五入
cvttsd2si eax, reg;
截断成整数
jmp fin

neg :
xor

eax
,
eax;
负数记
0
fin :
ENDM
