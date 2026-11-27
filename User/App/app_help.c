#include "app_help.h"
#include "Serial.h"

void App_Help_Print(void)
{
    Serial_Printf("\r\n---- Help ----\r\n");
    Serial_Printf("0-9 .      : number,  ^ : power,  %% : percent (value/100)\r\n");
    Serial_Printf("+ - * /    : operator,  ( ) : parentheses\r\n");
    Serial_Printf("Functions  : sqrt sin cos tan asin acos atan\r\n");
    Serial_Printf("             log(10-based) ln exp abs\r\n");
    Serial_Printf("Constants  : pi  e          Memory token: mr\r\n");
    Serial_Printf("Memory cmd : m+ (add last result)  m- (subtract)  mc (clear)\r\n");
    Serial_Printf("             mr used in expression, e.g. mr+5\r\n");
    Serial_Printf("= / Enter  : evaluate    Backspace : delete last char\r\n");
    Serial_Printf("C          : clear       ? : this help\r\n");
    Serial_Printf("Factorial  : ! (integer 0..170),  e.g. 5! = 120\r\n");
    Serial_Printf("Angle unit : RAD default (sin(pi/2)=1); toggle via {dr} / Fn3 key 0\r\n");
    Serial_Printf("After '=', press + - * / to keep using the result\r\n");
    Serial_Printf("Function keys (serial): type {name}, e.g. {sqrt}9) {pi} {m+} {=}\r\n");
    Serial_Printf("  names: sqrt sin cos tan asin acos atan log ln exp abs\r\n");
    Serial_Printf("         pi e mr ! ^ %% ( ) . ans  = c bs m+ m- mc dr\r\n");
    Serial_Printf("         A B D F X Y  stoA stoB stoD stoF stoX stoY\r\n");
    Serial_Printf("         hex dec oct bin  gcd lcm nPr nCr  frac abc dms  eng sci\r\n");
    Serial_Printf("         rand randint  sum ssum mean sd min max cnt  data sclr\r\n");
    Serial_Printf("Variables: A B D F X Y  (E=const e, C=clear; default 0)\r\n");
    Serial_Printf("  store last result: type stoA/stoB/stoD/stoF/stoX/stoY, or {stoA}\r\n");
    Serial_Printf("  use in expression: e.g. A*2+1\r\n");
    Serial_Printf("Base conv : {hex} {dec} {oct} {bin}  -> show last result in that base\r\n");
    Serial_Printf("Frac/DMS  : {frac} {abc} {dms}  -> 0.5=1/2, 1.5=1 1/2, 1.5=dms\r\n");
    Serial_Printf("Sci/Eng   : {sci} {eng}  -> 12345 = 1.2345e4 / 12.345e3\r\n");
    Serial_Printf("Percent   : 50%%=0.5, 200+10%%=220 (percent of the left operand)\r\n");
    Serial_Printf("Combinat. : gcd lcm nPr nCr (infix)  e.g. 5nPr2=20  12gcd8=4\r\n");
    Serial_Printf("Stat      : {data} add last result, {sclr} clear; read sum/ssum/mean/sd/min/max/cnt\r\n");
    Serial_Printf("Fit       : {xdata} add X, then slope/icpt/corr, predict lin(x)  (A+Bx)\r\n");
    Serial_Printf("Quadratic : disc(a,b,c) / quad(a,b,c) / quadm(a,b,c)  (roots of ax^2+bx+c=0)\r\n");
    Serial_Printf("Complex   : cre(a,b,c) + i*cim(a,b,c)  (complex roots when disc<0)\r\n");
    Serial_Printf("Cubic     : cub(a,b,c,d) / cubm / cubl  (real roots of ax^3+bx^2+cx+d=0)\r\n");
    Serial_Printf("Random    : rand = [0,1)   randint(10) = 0..9\r\n");
    Serial_Printf("Physical: long-press C ~0.6s cycles layers Fn1 -> Fn2 -> Fn3 -> Fn4 -> Fn5 -> Fn6 -> Fn7 -> Fn8 -> Base\r\n");
    Serial_Printf("  Fn3: key 0 = DEG/RAD toggle, key 1 = factorial !\r\n");
    Serial_Printf("  Fn4: keys 1-6 = recall A B D F X Y, keys 7 8 9 0 + - = store Ans\r\n");
    Serial_Printf("  Fn5: keys 1 2 3 4 = HEX DEC OCT BIN, 5 6 7 = frac abc dms, 8 9 = eng sci\r\n");
    Serial_Printf("  Fn6: keys 7 8 9 0 = nPr nCr gcd lcm (infix operators)\r\n");
    Serial_Printf("  Fn7: 0=randint 1=rand 2=sum 3=mean 4=sd 5=ssum 6=min 7=max 8=cnt 9=data +=sclr\r\n");
    Serial_Printf("  Fn8: 1=slope 2=icpt 3=corr 4=lin 5=quad 6=quadm 7=disc 8=xdata 9=cre +=cim -=cub *=cubm /=cubl 0=comma\r\n");
    Serial_Printf("          (any other key executes its Fn action and returns to Base)\r\n");
    Serial_Printf("> ");
}
