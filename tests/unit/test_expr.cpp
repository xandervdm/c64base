// run.py: -dFD_ARENA=5900 -dPOOL_BYTES_OVERRIDE=2600
// The command line: expressions and functions, and what it says about nonsense.
#include "cmdtest.h"

__noinline static void arithmetic(void) {
    SECTION("arithmetic");
    static const char* const t1[] = {
        "1+2", "3", "1 + 2 * 3", "7", "(1+2)*3", "9", "10-2-3", "5", "2*3+4*5", "26", "-5", "-5", "--5", "5", "-(2+3)", "-5", "+5", "5", "3*-2", "-6",
        "1/4", "0.25", "1/3", "0.33", "2/3", "0.67", "20/3", "6.67", "-20/3", "-6.67", "1/8", "0.13", "0.0825*100.50", "8.2913", "100.50*0.0825", "8.2913", "12.3456*1.5", "18.5184", "-0.0001*0.5", "-0.0001", "0.0001*0.4", "0.0000", "99999.99*1.1", "109999.989", "46340*46341", "2147441940", "46341*46341", "*** Numeric overflow", "2147483648", "*** Numeric overflow", "-2147483647", "-2147483647", "21474836.47*1", "21474836.47", "123.4567*0.0001*10000", "123.0000" , "10/2", "5.00", "-1/3", "-0.33", "1.000/3", "0.333", "0.1+0.2", "0.3", "1.5*1.5", "2.25",
        "12.50*3", "37.50", ".5+.25", "0.75", "1.10-1.1", "0.00", "0.0001*0.5", "0.0001", "1.23456*1", "1.2346", "100000*100000", "*** Numeric overflow",
        "214748364*10", "2147483640", "214748365*10", "*** Numeric overflow", "2147483647", "2147483647", "9999999999", "*** Numeric overflow",
        "1/0", "*** Division by zero", "0/5", "0.00", "2147483647+1", "*** Numeric overflow", "-2147483647-2", "*** Numeric overflow",
        "2000000000+2000000000", "*** Numeric overflow",
    };
    VALUES(t1);
    }
__noinline static void compare(void) {
    SECTION("comparisons");
    static const char* const t2[] = {
        "1<2", ".T.", "2<=2", ".T.", "2>2", ".F.", "3>=4", ".F.", "1=1.00", ".T.", "1<>1", ".F.", "1#2", ".T.", "1!=2", ".T.", "-1<0", ".T.",
        "\"abc\"=\"ABC\"", ".T.", "\"abc\"=\"ab\"", ".T.", "\"ab\"=\"abc\"", ".F.", "\"abc\"==\"ab\"", ".F.", "\"abc\"==\"abc  \"", ".T.",
        "'a'<'b'", ".T.", "[b]>[A]", ".T.", "'abc'=''", ".T.", "''=''", ".T.", "'b' $ 'abc'", ".T.", "'BC' $ 'abc'", ".T.", "'x' $ 'abc'", ".F.",
        "'abcd' $ 'abc'", ".F.", "'' $ 'abc'", ".T.", "ctod('1/2/2020')<ctod('2/1/2021')", ".T.", "ctod('1/2/2020')=ctod('01.02.2020')", ".T.",
        ".T.=.T.", ".T.", ".T.=.F.", ".F.",
    };
    VALUES(t2);
    SECTION("and, or, not");
    static const char* const t3[] = {
        ".T. .AND. .F.", ".F.", ".T..OR..F.", ".T.", ".NOT. .T.", ".F.", "! .F.", ".T.", ".not.1=2", ".T.", ".F. .AND. .F. .OR. .T.", ".T.",
        ".T. .OR. .T. .AND. .F.", ".T.", "(.T. .OR. .T.) .AND. .F.", ".F.", "1<2 .and. 2<3 .and. 3<4", ".T.", ".y.", ".T.", ".n.", ".F.",
        ".not. .not. .t.", ".T.",
    };
    VALUES(t3);
    }
__noinline static void functions(void) {
    SECTION("functions");
    static const char* const t4[] = {
        "upper('aBc1')", "ABC1", "trim('ab  ')+'|'", "ab|", "len('abc  ')", "5", "len(trim('abc  '))", "3", "len('')", "0", "substr('abcdef',2,3)", "bcd",
        "substr('abcdef',4)", "def", "substr('abc',2,99)", "bc", "substr('abc',9,2)+'|'", "|", "substr('abc',0,2)", "a", "substr('abc',-1,4)", "ab",
        "substr('abc',2,0)+'|'", "|", "substr('abc',2,-1)+'|'", "|", "left('abc',2)", "ab", "left('abc',9)", "abc", "left('abc',0)+'|'", "|",
        "right('abc',2)", "bc", "right('abc',9)", "abc", "right('abc',0)+'|'", "|", "'|'+str(5)+'|'", "|         5|",
        "'|'+str(5.567,6,1)+'|'", "|   5.6|", "str(123456,3)", "***", "'|'+str(-1.5,6,2)", "| -1.50", "str(1,99)", "1", "str(0,10,50)", "**********",
        "str(1,20,15)", "*** Numeric overflow", "val('12.5')+1", "13.5", "val('abc')", "0", "val(' -3 ')", "-3", "val('')", "0", "int(3.99)", "3",
        "int(-3.99)", "-3", "dtoc(ctod('5/6/2001'))", "05/06/2001", "year(ctod('5/6/2001'))", "2001", "month(ctod('5/6/2001'))", "6",
        "day(ctod('5/6/2001'))", "5", "year(ctod('99/6/2001'))", "0", "'|'+dtoc(ctod(''))+'|'", "|          |", "iif(1<2,'yes','no')", "yes",
        "iif(1>2,'yes','no')", "no", "iif(.T.,1,2)+1", "2", "recno()", "1", "deleted()", ".F.", "upper(left(trim('smith  ')+'x',6))", "SMITHX",
        "len('a'+'bc')", "3", "'ab '-'c'+'|'", "abc |",
    };
    VALUES(t4);
    }
__noinline static void nonsense(void) {
    SECTION("nonsense");
    static const char* const t5[] = {
        "'abc", "*** Missing quote", "(1+2", "*** Missing )", "1+", "*** Syntax error", "*3", "*** Syntax error", "foo", "*** Variable not found: FOO",
        "foo(1)", "*** Unknown function: FOO", "1+'a'", "*** Data type mismatch", "'a'*2", "*** Data type mismatch", "1='a'", "*** Data type mismatch",
        ".T.+1", "*** Data type mismatch", "1 .and. 2", "*** Data type mismatch", "upper(1)", "*** Data type mismatch",
        "left('a','b')", "*** Data type mismatch", "-'a'", "*** Data type mismatch", ".not. 1", "*** Data type mismatch", "upper()", "*** Missing value",
        "iif(.T.,1)", "*** Syntax error", "1 2", "*** Syntax error", "1)", "*** Syntax error", "%", "*** Syntax error", ".x.", "*** Syntax error",
        "1,,2", "*** Syntax error", "name name", "*** Syntax error", "(((((((1)))))))", "1", "((((((((1))))))))", "*** Too complex", ".not. .not. .not. .not. .not. .not. .not. .not. .not. .t.", "*** Too complex", "- - - - - - - - - -1", "*** Too complex",
        "1+(1+(1+(1+(1+(1+(1+(1+(1+(1+(1+(1+(1+(1+(1+(1+1)))))))))))))))", "*** Too complex",
        "name+name+name+name+name+name+name+name+name+name", "*** Text too long",
    };
    VALUES(t5);
    static const char* const t6[] = {
        "frobnicate", "*** Unknown command", "list for", "*** Syntax error", "list name for amt", "*** Data type mismatch",
        "list next", "*** Syntax error", "list next x", "*** Syntax error", "list to", "*** TO PRINT or TO FILE?", "replace", "*** Syntax error",
        "replace foo with 1", "*** Variable not found: FOO", "replace amt 1", "*** Syntax error", "replace amt with 'x'", "*** Data type mismatch",
        "replace amt with 123456.00", "*** Numeric overflow: AMT", "sum", "*** SUM what?", "sum name", "*** Data type mismatch",
        "go 99", "*** No such record", "go 0", "*** No such record", "go x", "*** Syntax error", "99", "*** No such record",
        "list record 9", "*** No such record", "count x", "*** Syntax error",
    };
    COMMANDS(t6);
    CHECK(!table.modified()); EQ(fs_waits, 0);
}
int main() { setup(); arithmetic(); compare(); functions(); nonsense(); return finish(HANGS); }
