/* NOTE(alex): This is the Windows entry point for the oBasic compiler.

*/

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <assert.h>
#include <string.h>

struct stream
{
    int LineIndex;
    char *At;
};

enum token_type
{
    UnrecognizedTokenType,
    IdentifierToken,
    EqualsToken,
    SemicolonToken,
    PlusToken,
    LessThanToken,
    StringToken,
    IntegerToken,
    EndOfStreamToken,
};

struct token
{
    token_type Type;
    char *Content;
    int Integer;
};

static bool
IsWhitespace(char Character)
{
    return((Character == ' ') ||
           (Character == '\t'));
}

static bool
IsEOL(char Character)
{
    return ((Character == '\n') ||
            (Character == '\r'));
}

static bool
IsAlpha(char Character)
{
    return(((Character >= 'a') && (Character <= 'z')) ||
           ((Character >= 'A') && (Character <= 'Z')));
}

static bool
IsNumeric(char Character)
{
    return((Character >= '0') && (Character <= '9'));
}

static void
SkipToNextLine(stream &Stream)
{
    while(*Stream.At && !IsEOL(*Stream.At))
    {
        ++Stream.At;
    }
    
    if(((Stream.At[0] == '\n') && (Stream.At[1] == '\r')) ||
       ((Stream.At[0] == '\r') && (Stream.At[1] == '\n')))
    {
        Stream.At += 2;
    }
    else if(IsEOL(*Stream.At))
    {
        ++Stream.At;
    }
    
    ++Stream.LineIndex;
}

static void
StripQuotesInPlace(char *String)
{
    char *Source = String;
    char *Dest = String;
    
    bool Escaped = false;
    while(*Source)
    {
        if(!Escaped &&
           ((*Source == '"') ||
            (*Source == '\'')))
        {
            ++Source;
        }
        else if(!Escaped &&
                (*Source == '\\'))
        {
            ++Source;
            Escaped = true;
        }
        else
        {
            *Dest++ = *Source++;
            Escaped = false;
        }
    }
    
    *Dest = '\0';
}

struct string_table
{
    char *StoreCurrent;
    char *StoreBase;
};

static void
InitializeStringTable(string_table &Table)
{
    Table.StoreCurrent = Table.StoreBase = (char *)malloc(1 << 24);
}

static char *
PushTableState(string_table &Table)
{
    return(Table.StoreCurrent);
}

static void
PopTableState(string_table &Table, char *Mark)
{
    Table.StoreCurrent = Mark;
}

static void
Cat(string_table &Table, char *String)
{
    while(*String) {*Table.StoreCurrent++ = *String++;}
}

static void
Cat(string_table &Table, char Character)
{
    *Table.StoreCurrent++ = Character;
}

static void
FreeStringTable(string_table &Table)
{
    free(Table.StoreBase);
    Table.StoreBase = 0;
    Table.StoreCurrent = 0;
}

static char *
ParseString(stream &Stream, string_table &Strings)
{
    char start_quote;
    
    start_quote = *Stream.At;
    
    assert((start_quote == '"') || (start_quote == '\''));
    ++Stream.At;
    
    char *Result = Strings.StoreCurrent;    
    while(*Stream.At && (*Stream.At != start_quote))
    {
        *Strings.StoreCurrent++ = *Stream.At++;
    }
    *Strings.StoreCurrent++ = '\0';

    if(*Stream.At == start_quote)
    {
        ++Stream.At;
    }
    else
    {
        printf("Unterminated string constant\n");
    }

    return(Result);
}

static char *
ParseIdentifier(stream &Stream, string_table &Strings)
{
    assert(IsAlpha(*Stream.At));
    
    char *Result = Strings.StoreCurrent;
    while(IsAlpha(*Stream.At) || IsNumeric(*Stream.At))
    {
        *Strings.StoreCurrent++ = *Stream.At++;
    }
    *Strings.StoreCurrent++ = '\0';
    
    return(Result);
}

static token
GetToken(stream &Stream, string_table &Strings)
{
    while(*Stream.At)
    {
        if((Stream.At[0] == '/') && (Stream.At[1] == '/'))
        {
            Stream.At += 2;
            SkipToNextLine(Stream);
        }
        else if(IsWhitespace(*Stream.At))
        {
            ++Stream.At;
        }
        else if(IsEOL(*Stream.At))
        {
            SkipToNextLine(Stream);
        }
        else
        {
            break;
        }
    }
    
    token Token;
    Token.Type = UnrecognizedTokenType;
    Token.Content = Stream.At;
    switch(*Stream.At)
    {
        case '=':
        {
            Token.Type = EqualsToken;
            ++Stream.At;
        } break;
        
        case ';':
        {
            Token.Type = SemicolonToken;
            ++Stream.At;
        } break;
        
        case '+':
        {
            Token.Type = PlusToken;
            ++Stream.At;
        } break;
        
        case '<':
        {
            Token.Type = LessThanToken;
            ++Stream.At;
        } break;
        
        case '\0':
        {
            Token.Type = EndOfStreamToken;
        } break;
        
        case '\'':
        case '"':
        {
            Token.Type = StringToken;
            Token.Content = ParseString(Stream, Strings);
        } break;
        
        default:
        {
            if(IsAlpha(*Stream.At))
            {
                Token.Type = IdentifierToken;
                Token.Content = ParseIdentifier(Stream, Strings);
            }
            else if(IsNumeric(*Stream.At))
            {
                Token.Type = IntegerToken;
                Token.Integer = atoi(Stream.At);
                while(IsNumeric(*Stream.At)) {++Stream.At;}
            }
        } break;
    }
    
    return(Token);
}

char *ReadEntireFile(char *FileName)
{
    FILE *f = fopen(FileName, "rb");
    fseek(f, 0, SEEK_END);
    long m = ftell(f);
    fseek(f, 0, SEEK_SET);
    
    char *Result = (char *)malloc(m + 1);
    fread(Result, m, 1, f);
    Result[m] = 0;
    
    fclose(f);
    
    return(Result);
}

char *KeywordTable[] =
{
    "if", "else", "for", "print",
};
size_t KeywordCount = sizeof(KeywordTable)/sizeof(KeywordTable[0]);

struct keyword_match
{
    bool Found;
    int Index;
};

keyword_match
GetKeyword(char *String)
{
    keyword_match Result = {};
    for(int KeywordIndex = 0;
        KeywordIndex < KeywordCount;
        ++KeywordIndex)
    {
        char *Keyword = KeywordTable[KeywordIndex];
        if(stricmp(String, Keyword) == 0)
        {
            Result.Index = KeywordIndex;
            Result.Found = true;
            break;
        }
    }
    return(Result);
}

enum instruction_type
{
    UnrecognizedInstructionType,
    IntegerConstantInstruction,
    StringConstantInstruction,
    OperatorInstruction,
    PrintInstruction,
    LoadInstruction,
    StoreInstruction,
    BranchInstruction,
    HaltInstruction,
};

enum branch_type
{
    BranchAlways,
    BranchIfFalse,
};

struct branch
{
    branch_type Type;
    int Index;
    bool Absolute;
};

struct instruction
{
    instruction_type Type;
    union
    {
        char *Variable;
        int Integer;
        char *String;
        token_type Operator;
        branch Branch;
    };
};

struct line_info
{
    int LineIndex;
    int InstructionIndex;
};

struct instruction_stream
{
    int Size;
    int MaxSize;
    instruction *At;
    int LineCount;
    line_info *Lines;
};

void
InitializeInstructionStream(instruction_stream &InStream)
{
    InStream.Size = 0;
    InStream.MaxSize = 1024;
    InStream.At = (instruction *)malloc(InStream.MaxSize * sizeof(*InStream.At));
    InStream.LineCount = 0;
    InStream.Lines = (line_info *)malloc(InStream.MaxSize * sizeof(*InStream.Lines));
}

void
FreeInstructionStream(instruction_stream &InStream)
{
    free(InStream.At);
    InStream.Size = 0;
    InStream.MaxSize = 0;
    InStream.At = 0;
}

instruction *
PushInstruction(instruction_stream &Stream, instruction_type Type)
{
    instruction *Result = Stream.At + Stream.Size;
    ++Stream.Size;
    Result->Type = Type;
    return(Result);
}

void
PushInstruction(instruction_stream &Stream, instruction_type Type, int Integer)
{
    instruction *Result = PushInstruction(Stream, Type);
    Result->Integer = Integer;
}

void
PushInstruction(instruction_stream &Stream, instruction_type Type, char *String)
{
    instruction *Result = PushInstruction(Stream, Type);
    Result->String = String;
}

void
PushInstruction(instruction_stream &Stream, instruction_type Type, token_type Operator)
{
    instruction *Result = PushInstruction(Stream, Type);
    Result->Operator = Operator;
}

void
PrintInstructionStream(instruction_stream Stream)
{
    for(int InstructionIndex = 0;
        InstructionIndex < Stream.Size;
        ++InstructionIndex)
    {
        instruction Instruction = Stream.At[InstructionIndex];
        switch(Instruction.Type)
        {
            case IntegerConstantInstruction:
            {
                printf("%03d INTEGER CONSTANT %d\n", InstructionIndex, Instruction.Integer);
            } break;
            
            case StringConstantInstruction:
            {
                printf("%03d STRING CONSTANT \"%s\"\n", InstructionIndex, Instruction.String);
            } break;
            
            case OperatorInstruction:
            {
                printf("%03d OPERATOR %d\n", InstructionIndex, Instruction.Operator);
            } break;
            
            case PrintInstruction:
            {
                printf("%03d PRINT\n", InstructionIndex);
            } break;
            
            case LoadInstruction:
            {
                printf("%03d LOAD \"%s\"\n", InstructionIndex, Instruction.String);
            } break;
            
            case StoreInstruction:
            {
                printf("%03d STORE \"%s\"\n", InstructionIndex, Instruction.String);
            } break;
            
            case BranchInstruction:
            {
                char *Type;
                switch(Instruction.Branch.Type)
                {
                    case BranchAlways: {Type = "ALWAYS";} break;
                    case BranchIfFalse: {Type = "IF FALSE";} break;
                    default:
                    {
                        assert(!"Invalid branch type");
                    } break;
                }
                
                printf("%03d BRANCH %s %d%s\n",
                       InstructionIndex, Type,
                       Instruction.Branch.Index,
                       Instruction.Branch.Absolute?" (ABSOLUTE)":"");
            } break;
            
            case HaltInstruction:
            {
                printf("%03d HALT\n", InstructionIndex);
            } break;
            
            default:
            {
                printf("%03d (INVALID INSTRUCTION)\n", InstructionIndex);
            } break;
        }
    }
}

void
PatchInstructionStream(instruction_stream Stream)
{
    for(int InstructionIndex = 0;
        InstructionIndex < Stream.Size;
        ++InstructionIndex)
    {
        instruction *Instruction = Stream.At + InstructionIndex;
        if((Instruction->Type == BranchInstruction) &&
           !Instruction->Branch.Absolute)
       {
            for(int LineIndex = 0;
                LineIndex < Stream.LineCount;
                ++LineIndex)
            {
                line_info *LineInfo = Stream.Lines + LineIndex;
                if(LineInfo->LineIndex == Instruction->Branch.Index)
                {
                    Instruction->Branch.Index = LineInfo->InstructionIndex;
                    break;
                }
            }
            Instruction->Branch.Absolute = true;
       }
    }
}

struct operator_expression;

enum expression_type
{
    UnrecognizedExpressionType,
    VariableExpression,
    IntegerExpression,
    StringExpression,
    OperatorExpression,
};

struct expression
{
    int LineIndex;
    expression_type Type;
    union
    {
        char *Variable;
        int Integer;
        char *String;
        operator_expression *Operator;
    };
};

struct operator_expression
{
    expression Left;
    token_type Type;
    expression Right;
};

void
PushInstruction(instruction_stream &Stream, expression Expression)
{
    switch(Expression.Type)
    {
        case VariableExpression:
        {
            PushInstruction(Stream, LoadInstruction, Expression.Variable);
        } break;
        
        case IntegerExpression:
        {
            PushInstruction(Stream, IntegerConstantInstruction, Expression.Integer);
        } break;
        
        case StringExpression:
        {
            PushInstruction(Stream, StringConstantInstruction, Expression.String);
        } break;
        
        case OperatorExpression:
        {
            PushInstruction(Stream, Expression.Operator->Left);
            PushInstruction(Stream, Expression.Operator->Right);
            PushInstruction(Stream, OperatorInstruction, Expression.Operator->Type);
        } break;
        
        default:
        {
            assert(!"Invalid expression type");
        } break;
    }
}

bool
IsOperatorToken(token_type Type)
{
    bool Result = false;
    switch(Type)
    {
        case EqualsToken:
        case PlusToken:
        case LessThanToken:
        {
            Result = true;
        } break;
    }
    return(Result);
}

expression
ParseExpression(stream &Stream, string_table &Strings)
{
    token Token = GetToken(Stream, Strings);
    
    expression Result = {};
    Result.LineIndex = Stream.LineIndex;
    switch(Token.Type)
    {
        case IdentifierToken:
        {
            keyword_match Match = GetKeyword(Token.Content);
            if(!Match.Found)
            {
                Result.Type = VariableExpression;
                Result.Variable = Token.Content;
            }
            else
            {
                printf("Unexpected keyword token '%s' where expression was expected", Token.Content);
            }
        } break;
        
        case IntegerToken:
        {
            Result.Type = IntegerExpression;
            Result.Integer = Token.Integer;
        } break;
        
        case StringToken:
        {
            Result.Type = StringExpression;
            Result.String = Token.Content;
            StripQuotesInPlace(Result.String);
        } break;
    }
    
    /* NOTE(alex): Cleverly, we can clone the stream anytime we
       need to make a restore point to check for optional tokens.
    */
    stream Saved = Stream;
    token OpToken = GetToken(Stream, Strings);
    if(IsOperatorToken(OpToken.Type))
    {
        operator_expression *Operator = (operator_expression *)malloc(sizeof(*Operator));
        memset(Operator, 0, sizeof(*Operator));
        Operator->Left = Result;
        Operator->Type = OpToken.Type;
        Operator->Right = ParseExpression(Stream, Strings);
        
        Result.Type = OperatorExpression;
        Result.Operator = Operator;
    }
    else
    {
        Stream = Saved;
    }
    
    return(Result);
}

void
ParseStatement(stream &Stream, string_table &Strings, instruction_stream &InStream)
{
    token Token = GetToken(Stream, Strings);
    switch(Token.Type)
    {
        case IdentifierToken:
        {
            stream Saved = Stream;
            token Equals = GetToken(Stream, Strings);
            if(Equals.Type == EqualsToken)
            {
                expression Expression = ParseExpression(Stream, Strings);
                PushInstruction(InStream, Expression);
                PushInstruction(InStream, StoreInstruction, Token.Content);
            }
            else
            {
                Stream = Saved;
                if(stricmp(Token.Content, "print") == 0)
                {
                    for(;;)
                    {
                        expression Expression = ParseExpression(Stream, Strings);
                        PushInstruction(InStream, Expression);
                        
                        Saved = Stream;
                        token Semicolon = GetToken(Stream, Strings);
                        if(Semicolon.Type == SemicolonToken)
                        {
                            /* NOTE(alex): Semicolon means we keep parsing! */
                        }
                        else
                        {
                            /* NOTE(alex): When we no longer see a semicolon, we stop parsing. */                                
                            Stream = Saved;
                            break;
                        }
                    }
                    
                    PushInstruction(InStream, PrintInstruction);
                }
                else if(stricmp(Token.Content, "if") == 0)
                {
                    expression Conditional = ParseExpression(Stream, Strings);
                    PushInstruction(InStream, Conditional);
                    instruction *Jump = PushInstruction(InStream, BranchInstruction);
                    
                    ParseStatement(Stream, Strings, InStream);
                    // instruction *JumpEnd = PushInstruction(InStream, BranchInstruction);
                    // JumpEnd->Branch.Type = BranchAlways;
                    // JumpEnd->Branch.Index = Stream.Size;
                    
                    Jump->Branch.Type = BranchIfFalse;
                    Jump->Branch.Index = InStream.Size;
                    Jump->Branch.Absolute = true;
                }
                else if(stricmp(Token.Content, "for") == 0)
                {
                    assert(!"Loops are not implemented yet");
                }
                else if(stricmp(Token.Content, "goto") == 0)
                {
                    token Index = GetToken(Stream, Strings);
                    if(Index.Type == IntegerToken)
                    {
                        instruction *Instruction = PushInstruction(InStream, BranchInstruction);
                        Instruction->Branch.Type = BranchAlways;
                        Instruction->Branch.Index = Index.Integer;
                        Instruction->Branch.Absolute = false;
                    }
                    else
                    {
                        printf("Expected branch address after 'goto'\n");
                        SkipToNextLine(Stream);
                    }
                }
            }
        } break;
        
        default:
        {
            printf("Unexpected token type begins line %d ('%c')\n",
                   Stream.LineIndex, *Stream.At);
            SkipToNextLine(Stream);
        } break;
    }
}

instruction_stream
ParseFile(stream &Stream, string_table &Strings)
{
    instruction_stream InStream;
    InitializeInstructionStream(InStream);
    
    bool Parsing = true;
    while(Parsing)
    {
        stream Saved = Stream;
        token Token = GetToken(Stream, Strings);
        switch(Token.Type)
        {
            case IntegerToken:
            {
                line_info LineInfo;
                LineInfo.LineIndex = Token.Integer;
                LineInfo.InstructionIndex = InStream.Size;
                InStream.Lines[InStream.LineCount++] = LineInfo;
            } break;
            
            case EndOfStreamToken:
            {
                Parsing = false;
            } break;
            
            default:
            {
                Stream = Saved;
                ParseStatement(Stream, Strings, InStream);
            } break;
        }
    }
    
    PatchInstructionStream(InStream);
    PushInstruction(InStream, HaltInstruction);
    
    return(InStream);
}

enum stack_value_type
{
    UnrecognizedStackValue,
    IntegerValue,
    StringValue,
};

struct stack_value
{
    stack_value_type Type;
    char *Name;
    union
    {
        int Integer;
        char *String;
    };
};

void
PrintStackValue(FILE *Stream, stack_value Value)
{
    switch(Value.Type)
    {
        case IntegerValue:
        {
            fprintf(Stream, "%d", Value.Integer);
        } break;
        
        case StringValue:
        {
            fprintf(Stream, "%s", Value.String);
        } break;
        
        default:
        {
            assert(!"Invalid stack value");
        } break;
    }
}

int
CompareStackValues(stack_value A, stack_value B)
{
    int Result = (A.Type == B.Type);
    if(Result)
    {
        switch(A.Type)
        {
            case IntegerValue:
            {
                Result = A.Integer - B.Integer;
            } break;
            
            case StringValue:
            {
                Result = strcmp(A.String, B.String);
            } break;
            
            default:
            {
                assert(!"Invalid stack value");
            } break;
        }
    }
    
    return(Result);
}

enum run_result
{
    NormalResult,
    InvalidInstructionResult,
    UnknownVariableResult,
    StackUnderflowResult,
};
run_result
RunInstructionStream(instruction_stream Stream)
{
    run_result Result = NormalResult;
    int InstructionIndex = 0;
    
    int StackAllocated = 64;
    int StackCount = 0;
    int VariableCount = 0;
    stack_value *Stack = (stack_value *)malloc(StackAllocated * sizeof(*Stack));
    
    bool Running = true;
    while(Running)
    {
        instruction Instruction = Stream.At[InstructionIndex];
        switch(Instruction.Type)
        {
            case IntegerConstantInstruction:
            {
                stack_value Value = {};
                Value.Type = IntegerValue;
                Value.Integer = Instruction.Integer;
                Stack[StackCount++] = Value;
            } break;
            
            case StringConstantInstruction:
            {
                stack_value Value = {};
                Value.Type = StringValue;
                Value.String = Instruction.String;
                Stack[StackCount++] = Value;
            } break;
            
            case OperatorInstruction:
            {
                if(StackCount >= 2)
                {
                    stack_value A = Stack[StackCount - 2];
                    stack_value B = Stack[StackCount - 1];
                    
                    switch(Instruction.Operator)
                    {
                        case EqualsToken:
                        {
                            stack_value AB = {};
                            AB.Type = IntegerValue;
                            AB.Integer = CompareStackValues(A, B) == 0;
                            --StackCount;
                            Stack[StackCount - 1] = AB;
                        } break;
                        
                        case LessThanToken:
                        {
                            stack_value AB = {};
                            AB.Type = IntegerValue;
                            AB.Integer = CompareStackValues(A, B) < 0;
                            --StackCount;
                            Stack[StackCount - 1] = AB;
                        } break;
                        
                        case PlusToken:
                        {
                            stack_value AB = {};
                            AB.Type = IntegerValue;
                            AB.Integer = A.Integer + B.Integer;
                            --StackCount;
                            Stack[StackCount - 1] = AB;
                        } break;
                        
                        default:
                        {
                            Result = InvalidInstructionResult;
                            Running = false;
                        } break;
                    }
                }
                else
                {
                    Result = StackUnderflowResult;
                    Running = false;
                }
            } break;
            
            case PrintInstruction:
            {
                FILE *File = stdout;
                for(int StackIndex = 0;
                    StackIndex < StackCount;
                    ++StackIndex)
                {
                    PrintStackValue(File, Stack[StackIndex]);
                }
                fputc('\n', File);
                StackCount = 0;
            } break;
            
            case LoadInstruction:
            {
                stack_value *Value = 0;
                for(int VariableIndex = 0;
                    VariableIndex < VariableCount;
                    ++VariableIndex)
                {
                    int StackIndex = StackAllocated - VariableIndex - 1;
                    stack_value *TestValue = Stack + StackIndex;
                    if(strcmp(TestValue->Name, Instruction.Variable) == 0)
                    {
                        Value = TestValue;
                        break;
                    }
                }
                
                if(Value)
                {
                    Stack[StackCount++] = *Value;
                }
                else
                {
                    Result = UnknownVariableResult;
                    Running = false;
                }
            } break;
            
            case StoreInstruction:
            {
                stack_value *Value = 0;
                for(int VariableIndex = 0;
                    VariableIndex < VariableCount;
                    ++VariableIndex)
                {
                    int StackIndex = StackAllocated - VariableIndex - 1;
                    stack_value *TestValue = Stack + StackIndex;
                    if(strcmp(TestValue->Name, Instruction.Variable) == 0)
                    {
                        Value = TestValue;
                        break;
                    }
                }
                
                if(StackCount >= 1)
                {
                    if(Value)
                    {
                        stack_value NewValue = Stack[--StackCount];
                        NewValue.Name = Instruction.Variable;
                        *Value = NewValue;
                    }
                    else
                    {
                        stack_value NewValue = Stack[--StackCount];
                        NewValue.Name = Instruction.Variable;
                        Stack[StackAllocated - VariableCount++ - 1] = NewValue;
                    }
                }
                else
                {
                    Result = StackUnderflowResult;
                    Running = false;
                }
            } break;
            
            case BranchInstruction:
            {
                int ComputedBranchIndex = Instruction.Branch.Index;

                switch(Instruction.Branch.Type)
                {
                    case BranchAlways:
                    {
                        InstructionIndex = ComputedBranchIndex;
                        continue; // NOTE(alex): Skip the increment!
                    } break;
                    
                    case BranchIfFalse:
                    {
                        if(StackCount >= 1)
                        {
                            bool Branch = false;
                            
                            stack_value Value = Stack[--StackCount];
                            switch(Value.Type)
                            {
                                case IntegerValue:
                                {
                                    Branch = (Value.Integer == 0);
                                } break;
                                
                                case StringValue:
                                {
                                    Branch = (!Value.String ||
                                              (*Value.String == '\0'));
                                } break;
                                
                                default:
                                {
                                    assert(!"Invalid stack value");
                                } break;
                            }
                            
                            if(Branch)
                            {
                                InstructionIndex = ComputedBranchIndex;
                                continue; // NOTE(alex): Skip the increment!
                            }
                        }
                        else
                        {
                            Result = StackUnderflowResult;
                            Running = false;
                        }
                    } break;
                    
                    default:
                    {
                        Result = InvalidInstructionResult;
                        Running = false;
                    } break;
                }
            } break;
            
            case HaltInstruction:
            {
                Running = false;
            } break;
            
            default:
            {
                Result = InvalidInstructionResult;
                Running = false;
            } break;
        }
        
        InstructionIndex += 1;
    }
    
    return(Result);
}

char *
ShiftArgs(int &ArgCount, char **&Args)
{
    char *Result = *Args;
    Args += 1;
    ArgCount -= 1;
    return(Result);
}

int
main(int ArgCount, char **Args)
{
    printf("oBasic v1.0 by Alex Overstreet\n");
    printf("NO WARRANTY IS EXPRESSED OR IMPLIED. USE AT YOUR OWN RISK.\n");
    printf("This program and its source code are in public domain. For the latest\n");
    printf("version or the source code, see https://www.overgroup.me/tools\n");
    printf("\n");
    
    string_table Strings;
    InitializeStringTable(Strings);
    
    char *InputFile = 0;
    for(int ArgIndex = 1;
        ArgIndex < ArgCount;
        ++ArgIndex)
    {
        char *Option = Args[ArgIndex];
        if(*Option == '-')
        {
            printf("error: Unrecognized option '%s'\n", Option);
        }
        else
        {
            InputFile = Option;
        }
    }
    
    if(InputFile)
    {
        char *FileData = ReadEntireFile(InputFile);
        
        stream Stream;
        Stream.At = FileData;
        Stream.LineIndex = 1;
        instruction_stream InStream = ParseFile(Stream, Strings);
        
        PrintInstructionStream(InStream);
        run_result RunResult = RunInstructionStream(InStream);
    }
    else
    {
        printf("Usage: %s [input file] ...\n", Args[0]);
    }
    
    return 0;
}