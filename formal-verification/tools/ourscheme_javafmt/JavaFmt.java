import java.io.*;
/** Reference for FLOAT printing: Double.parseDouble + String.format("%.3f"/"%.6f") (the Java
 *  library functions named in OurSchemeProj1.md p.2), plus the near-half banner rule. */
public class JavaFmt {
  public static void main(String[] a) throws IOException {
    BufferedReader r = new BufferedReader(new InputStreamReader(System.in));
    StringBuilder sb = new StringBuilder();
    String line;
    while ((line = r.readLine()) != null) {
      if (line.isEmpty()) continue;
      double x = Double.parseDouble(line);
      double t = x * 1000; double fr = t - Math.floor(t);
      if (Math.abs(fr - 0.5) < 0.002)
        sb.append("W<").append(String.format("%.6f", x)).append(">\n");
      else sb.append(String.format("%.3f", x)).append("\n");
    }
    System.out.print(sb);
  }
}
