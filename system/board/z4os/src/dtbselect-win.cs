using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;

class DtbSelect
{
    class Item { public string Label; public string Menu; }

    static void Clear() { try { Console.Clear(); } catch { } }

    static void Pause() { Console.WriteLine("按回车退出..."); Console.ReadLine(); }

    static void Main()
    {
        try { Console.OutputEncoding = new UTF8Encoding(false); } catch { }
        try { Console.Title = "Z4OS 机型（DTB）选择器"; } catch { }

        string dir = AppDomain.CurrentDomain.BaseDirectory;
        string conf = Path.Combine(Path.Combine(dir, "extlinux"), "extlinux.conf");
        if (!File.Exists(conf))
        {
            Console.WriteLine("找不到 " + conf);
            Console.WriteLine("请把本程序放在启动卡根目录（与 extlinux 文件夹同一层）再运行。");
            Pause();
            return;
        }

        while (true)
        {
            string text;
            try { text = File.ReadAllText(conf, Encoding.UTF8); }
            catch (Exception ex) { Console.WriteLine("读取失败: " + ex.Message); Pause(); return; }

            List<Item> items = new List<Item>();
            string cur = "";
            string[] lines = text.Replace("\r\n", "\n").Split('\n');
            foreach (string ln in lines)
            {
                string t = ln.Trim();
                Match m;
                if ((m = Regex.Match(t, "^DEFAULT\\s+(\\S+)")).Success) { cur = m.Groups[1].Value; continue; }
                if ((m = Regex.Match(t, "^LABEL\\s+(\\S+)")).Success)
                {
                    Item it = new Item(); it.Label = m.Groups[1].Value; it.Menu = it.Label; items.Add(it); continue;
                }
                if (items.Count > 0 && (m = Regex.Match(t, "^MENU\\s+LABEL\\s+(.+)$")).Success)
                {
                    Item last = items[items.Count - 1];
                    if (last.Menu == last.Label) last.Menu = m.Groups[1].Value.Trim();
                }
            }
            if (items.Count == 0) { Console.WriteLine("extlinux.conf 里没找到 LABEL"); Pause(); return; }

            Clear();
            Console.WriteLine();
            Console.WriteLine("  Z4OS 启动机型选择（DTB）");
            Console.WriteLine();
            for (int i = 0; i < items.Count; i++)
            {
                string mark = items[i].Label == cur ? "   \u2190 当前" : "";
                Console.WriteLine(string.Format("  {0,2}) {1}  [{2}]{3}", i + 1, items[i].Menu, items[i].Label, mark));
            }
            Console.WriteLine("   0) 退出");
            Console.WriteLine();
            Console.Write("请输入编号: ");
            string ans = Console.ReadLine();
            if (ans == null) return;
            ans = ans.Trim();
            if (ans == "0") break;
            int k;
            if (!int.TryParse(ans, out k)) continue;
            if (k < 1 || k > items.Count) continue;
            string pick = items[k - 1].Label;
            if (pick == cur) { Console.WriteLine("已经是 " + pick); System.Threading.Thread.Sleep(1000); continue; }

            string nl = text.Contains("\r\n") ? "\r\n" : "\n";
            Regex re = new Regex("(?m)^([ \\t]*)DEFAULT[ \\t]+[^\\r\\n]*");
            string nw = re.Replace(text, "$1DEFAULT " + pick);
            if (nw == text) nw = text + (text.EndsWith("\n") ? "" : nl) + "DEFAULT " + pick + nl;

            try { File.WriteAllText(conf, nw, new UTF8Encoding(false)); }
            catch (Exception ex) { Console.WriteLine("写入失败: " + ex.Message); Pause(); return; }

            Console.WriteLine();
            Console.WriteLine("已设置 DEFAULT = " + pick);
            Console.WriteLine("把卡插回掌机开机即可。");
            Console.WriteLine();
            Pause();
            break;
        }
    }
}