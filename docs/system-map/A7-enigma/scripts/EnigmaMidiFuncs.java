// Decompiles every function that references a string matching args[0] (regex) or calls an external symbol matching args[1] (regex).
// Usage: -postScript EnigmaMidiFuncs.java '<string-regex>' '<symbol-regex>'   (A7-enigma, 2026-12-14)
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import ghidra.program.model.address.*;
import ghidra.program.model.data.StringDataInstance;
import java.util.*;
import java.util.regex.*;

public class EnigmaMidiFuncs extends GhidraScript {
    public void run() throws Exception {
        String[] a = getScriptArgs();
        Pattern sp = Pattern.compile(a[0]), yp = Pattern.compile(a[1]);
        Listing L = currentProgram.getListing();
        ReferenceManager rm = currentProgram.getReferenceManager();
        FunctionManager fm = currentProgram.getFunctionManager();
        TreeMap<Address, String> why = new TreeMap<>();
        for (Data d : L.getDefinedData(true)) {
            if (!d.hasStringValue()) continue;
            String s = String.valueOf(d.getValue());
            if (!sp.matcher(s).find()) continue;
            for (Reference r : rm.getReferencesTo(d.getAddress())) {
                Function f = fm.getFunctionContaining(r.getFromAddress());
                if (f != null) why.merge(f.getEntryPoint(), "str:\"" + s + "\"", (x, y) -> x + " | " + y);
                // cfstring indirection: references to the CFString struct that points at this data
                for (Reference r2 : rm.getReferencesTo(r.getFromAddress())) {
                    Function f2 = fm.getFunctionContaining(r2.getFromAddress());
                    if (f2 != null) why.merge(f2.getEntryPoint(), "cfstr:\"" + s + "\"", (x, y) -> x + " | " + y);
                }
            }
        }
        for (Symbol sym : currentProgram.getSymbolTable().getAllSymbols(true)) {
            if (!yp.matcher(sym.getName()).matches()) continue;
            for (Reference r : rm.getReferencesTo(sym.getAddress())) {
                Function f = fm.getFunctionContaining(r.getFromAddress());
                if (f != null) why.merge(f.getEntryPoint(), "call:" + sym.getName(), (x, y) -> x.contains(sym.getName()) ? x : x + " | call:" + sym.getName());
            }
            // calls through stubs
            Function stub = fm.getFunctionAt(sym.getAddress());
            if (stub != null) for (Reference r : rm.getReferencesTo(stub.getEntryPoint())) {
                Function f = fm.getFunctionContaining(r.getFromAddress());
                if (f != null) why.merge(f.getEntryPoint(), "call:" + sym.getName(), (x, y) -> x.contains(sym.getName()) ? x : x + " | call:" + sym.getName());
            }
        }
        DecompInterface di = new DecompInterface(); di.openProgram(currentProgram);
        for (Map.Entry<Address, String> e : why.entrySet()) {
            Function f = fm.getFunctionAt(e.getKey());
            println("=== " + f.getName(true) + " @ " + f.getEntryPoint() + " === [" + e.getValue() + "]");
            DecompileResults r = di.decompileFunction(f, 120, monitor);
            println(r.getDecompiledFunction() == null ? "(decompile failed)" : r.getDecompiledFunction().getC());
        }
    }
}
