// Descompila funciones dando su ENTRADA; si Ghidra no la tenia, la desensambla y la crea primero (diagnostico).
//
//   analyzeHeadless <carpeta del proyecto> <proyecto> -process EBOOT.elf -noanalysis -scriptPath tools/ghidra \
//       -postScript ReFineDecompileAt.java <salida.c> 0x34d308 [0x...]
//
// El analisis de Ghidra no encuentra todas las funciones que si encuentra el lifter (en F2nd, 6 254 contra 22 423), y
// ReFineDecompile.java solo descompila las que ya existen. Este escribe el pseudo-C en <salida.c> (no en el log). Crea
// funciones en el proyecto: no usar con -readOnly.
//@category Re:Fine
import java.io.FileWriter;
import java.io.PrintWriter;

import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;

public class ReFineDecompileAt extends GhidraScript {
    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        DecompInterface dec = new DecompInterface();
        dec.openProgram(currentProgram);
        try (PrintWriter out = new PrintWriter(new FileWriter(args[0]))) {
            for (int i = 1; i < args.length; i++) {
                Address addr = currentProgram.getAddressFactory().getDefaultAddressSpace().getAddress(Long.decode(args[i]));
                Function f = getFunctionAt(addr);
                if (f == null) {
                    new DisassembleCommand(addr, null, true).applyTo(currentProgram, monitor);
                    new CreateFunctionCmd(addr).applyTo(currentProgram, monitor);
                    f = getFunctionAt(addr);
                }
                out.println("// ==== " + args[i] + " -> " + (f == null ? "(no se pudo crear)" : f.getName()));
                if (f == null) continue;
                DecompileResults res = dec.decompileFunction(f, 300, monitor);
                out.println(res.decompileCompleted() ? res.getDecompiledFunction().getC() : "// fallo: " + res.getErrorMessage());
            }
        }
        dec.dispose();
    }
}
