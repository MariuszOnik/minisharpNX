/* MiniSharp - Exception and the common exceptions of .NET, written in MiniSharp (ms_register_source): a program that
 * declares a class of the same name uses its own one. The VM (lang/vm.c, sys_throw) makes runtime errors into these
 * classes by name and reads the hidden fields __message (the message) and __error (the text of an unhandled one:
 * "line 7 (Program.Main): ..."), so Exception must keep those two fields. Not here: StackTrace, Data, HResult. */
#include "lib.h"
#include "ms.h"

#define EX3(cls, base, msg) \
    "class " cls " : " base "\n{\n" \
    "    public " cls "() : base(\"" msg "\") { }\n" \
    "    public " cls "(string message) : base(message) { }\n" \
    "    public " cls "(string message, Exception innerException) : base(message, innerException) { }\n}\n"

static const char EXCEPTION_SRC[] =
    "class Exception\n"
    "{\n"
    "    private string __message;\n"
    "    private string __error;\n"
    "    private Exception __inner;\n"
    "    public Exception() { }\n"
    "    public Exception(string message) { __message = message; }\n"
    "    public Exception(string message, Exception innerException) { __message = message; __inner = innerException; }\n"
    "    public virtual string Message => __message ?? \"Exception of type '\" + base.ToString() + \"' was thrown.\";\n"
    "    public Exception InnerException => __inner;\n"
    "    public override string ToString() => base.ToString() + \": \" + Message;\n"
    "}\n"
    EX3("SystemException", "Exception", "System error.")
    EX3("ApplicationException", "Exception", "Error in the application.")
    "class ArgumentException : SystemException\n"
    "{\n"
    "    private string __param;\n"
    "    public ArgumentException() : base(\"Value does not fall within the expected range.\") { }\n"
    "    public ArgumentException(string message) : base(message) { }\n"
    "    public ArgumentException(string message, Exception innerException) : base(message, innerException) { }\n"
    "    public ArgumentException(string message, string paramName) : base(message) { __param = paramName; }\n"
    "    public string ParamName => __param;\n"
    "    public override string Message => __param == null ? base.Message : base.Message + \" (Parameter '\" + __param + \"')\";\n"
    "}\n"
    "class ArgumentNullException : ArgumentException\n"
    "{\n"
    "    public ArgumentNullException() : base(\"Value cannot be null.\") { }\n"
    "    public ArgumentNullException(string paramName) : base(\"Value cannot be null.\", paramName) { }\n"
    "    public ArgumentNullException(string paramName, string message) : base(message, paramName) { }\n"
    "    public ArgumentNullException(string message, Exception innerException) : base(message, innerException) { }\n"
    "}\n"
    "class ArgumentOutOfRangeException : ArgumentException\n"
    "{\n"
    "    public ArgumentOutOfRangeException() : base(\"Specified argument was out of the range of valid values.\") { }\n"
    "    public ArgumentOutOfRangeException(string paramName) : base(\"Specified argument was out of the range of valid values.\", paramName) { }\n"
    "    public ArgumentOutOfRangeException(string paramName, string message) : base(message, paramName) { }\n"
    "    public ArgumentOutOfRangeException(string message, Exception innerException) : base(message, innerException) { }\n"
    "}\n"
    EX3("IndexOutOfRangeException", "SystemException", "Index was outside the bounds of the array.")
    EX3("NullReferenceException", "SystemException", "Object reference not set to an instance of an object.")
    EX3("InvalidOperationException", "SystemException", "Operation is not valid due to the current state of the object.")
    EX3("InvalidCastException", "SystemException", "Specified cast is not valid.")
    EX3("FormatException", "SystemException", "One of the identified items was in an invalid format.")
    EX3("KeyNotFoundException", "SystemException", "The given key was not present in the dictionary.")
    EX3("NotImplementedException", "SystemException", "The method or operation is not implemented.")
    EX3("IOException", "SystemException", "I/O error occurred.")
    EX3("FileNotFoundException", "IOException", "Unable to find the specified file.")
    EX3("DirectoryNotFoundException", "IOException", "Attempted to access a path that is not on the disk.")
    EX3("EndOfStreamException", "IOException", "Unable to read beyond the end of the stream.")
    EX3("NotSupportedException", "SystemException", "Specified method is not supported.")
    EX3("ArithmeticException", "SystemException", "Overflow or underflow in the arithmetic operation.")
    EX3("DivideByZeroException", "ArithmeticException", "Attempted to divide by zero.")
    EX3("OverflowException", "ArithmeticException", "Arithmetic operation resulted in an overflow.");

void lib_register_exception(void) { ms_register_source(EXCEPTION_SRC); }
