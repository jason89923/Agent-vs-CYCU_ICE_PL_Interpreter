import java.io.*;
import java.lang.reflect.*;
import java.net.*;
import java.nio.charset.Charset;
import java.nio.file.*;
import java.security.Permission;

/**
 * Runs the teacher's jars (black box) many times inside one JVM.  Each run gets a fresh
 * URLClassLoader (fresh static state), System.in/out/err redirected to memory, and a new thread
 * named "main" with the default stack size; System.exit is intercepted.
 *
 * Protocol (one request per stdin line, tab separated):
 *   classpath(;-separated jars) TAB mainClass TAB inputFile TAB outputFile TAB errorFile TAB timeoutMs
 * Reply line: "DONE <rc>" (rc = exit status, 1 for an uncaught throwable) or "DONE TIMEOUT"
 * (the JVM halts after a timeout; the driver restarts it).
 */
public class TeacherHarness {
    static final class ExitError extends Error {
        final int status;
        ExitError(int s) { super("System.exit(" + s + ")"); status = s; }
    }

    static Thread harnessThread;

    @SuppressWarnings("removal")
    public static void main(String[] args) throws Exception {
        harnessThread = Thread.currentThread();
        final PrintStream realOut = System.out;
        final InputStream realIn = System.in;
        final Charset cs = Charset.forName(System.getProperty("stdout.encoding", System.getProperty("sun.stdout.encoding", Charset.defaultCharset().name())));
        System.setSecurityManager(new SecurityManager() {
            @Override public void checkExit(int status) {
                if (Thread.currentThread() != harnessThread) throw new ExitError(status);
            }
            @Override public void checkPermission(Permission perm) { }
            @Override public void checkPermission(Permission perm, Object ctx) { }
        });
        BufferedReader cmd = new BufferedReader(new InputStreamReader(realIn, "UTF-8"));
        String line;
        while ((line = cmd.readLine()) != null) {
            if (line.isEmpty()) continue;
            final String[] f = line.split("\t");
            String[] jars = f[0].split(java.util.regex.Pattern.quote(File.pathSeparator));
            URL[] urls = new URL[jars.length];
            for (int i = 0; i < jars.length; i++) urls[i] = new File(jars[i]).toURI().toURL();
            byte[] input = Files.readAllBytes(Paths.get(f[2]));
            long timeout = Long.parseLong(f[5]);
            ByteArrayOutputStream bo = new ByteArrayOutputStream();
            ByteArrayOutputStream be = new ByteArrayOutputStream();
            final PrintStream po = new PrintStream(bo, true, cs);
            final PrintStream pe = new PrintStream(be, true, cs);
            final int[] rc = {0};
            final URLClassLoader cl = new URLClassLoader(urls, ClassLoader.getPlatformClassLoader());
            System.setIn(new ByteArrayInputStream(input));
            System.setOut(po);
            System.setErr(pe);
            Thread t = new Thread(null, () -> {
                try {
                    Class<?> c = Class.forName(f[1], true, cl);
                    Method m = c.getDeclaredMethod("main", String[].class); m.setAccessible(true);
                    m.invoke(null, (Object) new String[0]);
                } catch (InvocationTargetException e) {
                    Throwable x = e.getCause();
                    if (x instanceof ExitError) rc[0] = ((ExitError) x).status;
                    else { rc[0] = 1; pe.print("Exception in thread \"main\" "); x.printStackTrace(pe); }
                } catch (ExitError e) {
                    rc[0] = e.status;
                } catch (Throwable x) {
                    rc[0] = 1; pe.print("Exception in thread \"main\" "); x.printStackTrace(pe);
                }
            }, "main", 0);
            t.start();
            t.join(timeout);
            System.setOut(realOut);
            System.setErr(realOut);
            po.flush(); pe.flush();
            Files.write(Paths.get(f[3]), bo.toByteArray());
            Files.write(Paths.get(f[4]), be.toByteArray());
            if (t.isAlive()) {
                realOut.println("DONE TIMEOUT");
                realOut.flush();
                Runtime.getRuntime().halt(9);
            }
            try { cl.close(); } catch (IOException e) { }
            realOut.println("DONE " + rc[0]);
            realOut.flush();
        }
    }
}

