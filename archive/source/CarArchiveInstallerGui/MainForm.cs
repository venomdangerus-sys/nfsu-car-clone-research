using System;
using System.Drawing;
using System.IO;
using System.Windows.Forms;
using CarInstallerCore;

namespace CarArchiveInstallerGui
{
    public sealed class MainForm : Form
    {
        private readonly TextBox txtArchive = new TextBox();
        private readonly TextBox txtGameRoot = new TextBox();
        private readonly ComboBox cmbDonor = new ComboBox();
        private readonly TextBox txtName = new TextBox();
        private readonly TextBox txtManufacturer = new TextBox();
        private readonly CheckBox chkSnapshot = new CheckBox();
        private readonly TextBox txtArtifactsDir = new TextBox();
        private readonly CheckBox chkGitCommit = new CheckBox();
        private readonly TextBox txtGitRepo = new TextBox();
        private readonly CheckBox chkReplaceMode = new CheckBox();
        private readonly Button btnAnalyze = new Button();
        private readonly Button btnApply = new Button();
        private readonly DataGridView grid = new DataGridView();
        private readonly Label lblTextureSummary = new Label();
        private readonly DataGridView textureGrid = new DataGridView();
        private readonly TextBox txtLog = new TextBox();

        private InstallSession session;

        public MainForm()
        {
            Text = "CarArchiveInstaller — установка машин из архивов на донора";
            Width = 980;
            Height = 900;
            StartPosition = FormStartPosition.CenterScreen;
            Font = new Font("Segoe UI", 9F);

            int y = 12;
            AddLabeled("Архив (.rar / .zip / папка):", ref y, txtArchive, "Обзор...", BrowseArchive);
            AddLabeled("Папка игры (game root):", ref y, txtGameRoot, "Обзор...", BrowseGameRoot);
            txtGameRoot.Text = @"C:\Games\NFSU Graphics Menu Test";

            Label lblDonor = new Label { Text = "Донор (с кого клонировать):", Left = 12, Top = y, Width = 220, AutoSize = false };
            cmbDonor.Left = 240; cmbDonor.Top = y - 2; cmbDonor.Width = 560; cmbDonor.DropDownStyle = ComboBoxStyle.DropDown;
            Button btnRefreshDonors = new Button { Text = "Обновить список", Left = 810, Top = y - 3, Width = 150 };
            btnRefreshDonors.Click += (s, e) => RefreshDonors();
            cmbDonor.TextChanged += (s, e) => { if (chkReplaceMode.Checked) txtName.Text = cmbDonor.Text; };
            Controls.Add(lblDonor); Controls.Add(cmbDonor); Controls.Add(btnRefreshDonors);
            y += 32;

            chkReplaceMode.Text = "Режим замены: установить прямо в слот донора (гарантированно покажется в списке, но донор теряет свой вид)";
            chkReplaceMode.Left = 12; chkReplaceMode.Top = y; chkReplaceMode.Width = 920; chkReplaceMode.AutoSize = false;
            chkReplaceMode.CheckedChanged += (s, e) => UpdateReplaceModeUi();
            Controls.Add(chkReplaceMode);
            y += 26;

            AddLabeledSimple("Новое имя машины (CollectionName, напр. GT500):", ref y, txtName);
            AddLabeledSimple("Производитель (необязательно, напр. FORD):", ref y, txtManufacturer);

            chkSnapshot.Text = "Делать снапшот установленных файлов в папку проекта:";
            chkSnapshot.Left = 12; chkSnapshot.Top = y; chkSnapshot.Width = 340; chkSnapshot.AutoSize = false;
            txtArtifactsDir.Left = 360; txtArtifactsDir.Top = y - 2; txtArtifactsDir.Width = 440;
            Button btnBrowseArtifacts = new Button { Text = "Обзор...", Left = 810, Top = y - 3, Width = 150 };
            btnBrowseArtifacts.Click += (s, e) => BrowseFolder(txtArtifactsDir);
            Controls.Add(chkSnapshot); Controls.Add(txtArtifactsDir); Controls.Add(btnBrowseArtifacts);
            y += 32;

            chkGitCommit.Text = "Коммитить снапшот в git, репозиторий:";
            chkGitCommit.Left = 12; chkGitCommit.Top = y; chkGitCommit.Width = 340; chkGitCommit.AutoSize = false;
            txtGitRepo.Left = 360; txtGitRepo.Top = y - 2; txtGitRepo.Width = 440;
            Button btnBrowseGitRepo = new Button { Text = "Обзор...", Left = 810, Top = y - 3, Width = 150 };
            btnBrowseGitRepo.Click += (s, e) => BrowseFolder(txtGitRepo);
            Controls.Add(chkGitCommit); Controls.Add(txtGitRepo); Controls.Add(btnBrowseGitRepo);
            y += 40;

            btnAnalyze.Text = "1. Проверить (ничего не меняет)";
            btnAnalyze.Left = 12; btnAnalyze.Top = y; btnAnalyze.Width = 300; btnAnalyze.Height = 32;
            btnAnalyze.Click += (s, e) => RunAnalyze();
            btnApply.Text = "2. Установить";
            btnApply.Left = 324; btnApply.Top = y; btnApply.Width = 220; btnApply.Height = 32;
            btnApply.Enabled = false;
            btnApply.Click += (s, e) => RunApply();
            Controls.Add(btnAnalyze); Controls.Add(btnApply);
            y += 44;

            Label lblGrid = new Label { Text = "Покрытие геометрии по категориям деталей:", Left = 12, Top = y, Width = 500, AutoSize = false };
            Controls.Add(lblGrid);
            y += 22;

            grid.Left = 12; grid.Top = y; grid.Width = 948; grid.Height = 170;
            grid.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
            grid.ReadOnly = true;
            grid.AllowUserToAddRows = false;
            grid.AllowUserToDeleteRows = false;
            grid.RowHeadersVisible = false;
            grid.AutoSizeColumnsMode = DataGridViewAutoSizeColumnsMode.Fill;
            grid.Columns.Add("Group", "Категория");
            grid.Columns.Add("Present", "Есть");
            grid.Columns.Add("Total", "Ожидается");
            grid.Columns.Add("Status", "Статус");
            Controls.Add(grid);
            y += 178;

            lblTextureSummary.Text = "Текстуры (TEXTURES.BIN): ещё не проверено.";
            lblTextureSummary.Left = 12; lblTextureSummary.Top = y; lblTextureSummary.Width = 948; lblTextureSummary.AutoSize = false;
            lblTextureSummary.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
            Controls.Add(lblTextureSummary);
            y += 22;

            textureGrid.Left = 12; textureGrid.Top = y; textureGrid.Width = 948; textureGrid.Height = 140;
            textureGrid.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
            textureGrid.ReadOnly = true;
            textureGrid.AllowUserToAddRows = false;
            textureGrid.AllowUserToDeleteRows = false;
            textureGrid.RowHeadersVisible = false;
            textureGrid.AutoSizeColumnsMode = DataGridViewAutoSizeColumnsMode.Fill;
            textureGrid.Columns.Add("Key", "Ключ");
            textureGrid.Columns.Add("Name", "Текстура");
            textureGrid.Columns.Add("Size", "Размер");
            textureGrid.Columns.Add("Declared", "Заявлено mip");
            textureGrid.Columns.Add("Implied", "По факту mip");
            Controls.Add(textureGrid);
            y += 148;

            Label lblLog = new Label { Text = "Журнал:", Left = 12, Top = y, Width = 200, AutoSize = false };
            Controls.Add(lblLog);
            y += 20;

            txtLog.Left = 12; txtLog.Top = y; txtLog.Width = 948; txtLog.Height = ClientSize.Height - y - 12;
            txtLog.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;
            txtLog.Multiline = true;
            txtLog.ScrollBars = ScrollBars.Vertical;
            txtLog.ReadOnly = true;
            txtLog.Font = new Font("Consolas", 9F);
            Controls.Add(txtLog);
        }

        private void AddLabeled(string labelText, ref int y, TextBox box, string buttonText, EventHandler onClick)
        {
            Label lbl = new Label { Text = labelText, Left = 12, Top = y, Width = 220, AutoSize = false };
            box.Left = 240; box.Top = y - 2; box.Width = 560;
            Button btn = new Button { Text = buttonText, Left = 810, Top = y - 3, Width = 150 };
            btn.Click += onClick;
            Controls.Add(lbl); Controls.Add(box); Controls.Add(btn);
            y += 32;
        }

        private void AddLabeledSimple(string labelText, ref int y, TextBox box)
        {
            Label lbl = new Label { Text = labelText, Left = 12, Top = y, Width = 340, AutoSize = false };
            box.Left = 360; box.Top = y - 2; box.Width = 600;
            Controls.Add(lbl); Controls.Add(box);
            y += 32;
        }

        private void BrowseArchive(object sender, EventArgs e)
        {
            using var ofd = new OpenFileDialog { Filter = "Архивы (*.rar;*.zip)|*.rar;*.zip|Все файлы|*.*" };
            if (ofd.ShowDialog(this) == DialogResult.OK) txtArchive.Text = ofd.FileName;
        }

        private void BrowseGameRoot(object sender, EventArgs e)
        {
            using var fbd = new FolderBrowserDialog { SelectedPath = txtGameRoot.Text };
            if (fbd.ShowDialog(this) == DialogResult.OK) txtGameRoot.Text = fbd.SelectedPath;
        }

        private void BrowseFolder(TextBox target)
        {
            using var fbd = new FolderBrowserDialog();
            if (fbd.ShowDialog(this) == DialogResult.OK) target.Text = fbd.SelectedPath;
        }

        private void Log(string line)
        {
            if (InvokeRequired) { Invoke(new Action(() => Log(line))); return; }
            txtLog.AppendText(line + Environment.NewLine);
        }

        private void UpdateReplaceModeUi()
        {
            txtName.Enabled = !chkReplaceMode.Checked;
            if (chkReplaceMode.Checked) txtName.Text = cmbDonor.Text;
        }

        private void RefreshDonors()
        {
            try
            {
                var names = Installer.ListCarNames(txtGameRoot.Text);
                string current = cmbDonor.Text;
                cmbDonor.Items.Clear();
                cmbDonor.Items.AddRange(names.ToArray());
                if (!string.IsNullOrEmpty(current)) cmbDonor.Text = current;
                Log($"Список машин обновлён: {names.Count} шт.");
            }
            catch (Exception ex)
            {
                MessageBox.Show(this, ex.Message, "Ошибка", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        private void RunAnalyze()
        {
            session = null;
            btnApply.Enabled = false;
            grid.Rows.Clear();
            textureGrid.Rows.Clear();
            lblTextureSummary.Text = "Текстуры (TEXTURES.BIN): ещё не проверено.";

            if (string.IsNullOrWhiteSpace(txtArchive.Text) || string.IsNullOrWhiteSpace(cmbDonor.Text) ||
                string.IsNullOrWhiteSpace(txtName.Text) || string.IsNullOrWhiteSpace(txtGameRoot.Text))
            {
                MessageBox.Show(this, "Заполните архив, донора, новое имя и папку игры.", "Не хватает данных", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }

            btnAnalyze.Enabled = false;
            try
            {
                Log("--- Проверка ---");
                session = Installer.Analyze(txtArchive.Text, cmbDonor.Text, txtName.Text,
                    string.IsNullOrWhiteSpace(txtManufacturer.Text) ? null : txtManufacturer.Text,
                    txtGameRoot.Text, Log);

                Log($"Новая GEOMETRY.BIN реально содержит {session.RealMeshCount} мешей.");
                foreach (var c in session.Coverage)
                {
                    int rowIndex = grid.Rows.Add(c.Group, c.Present, c.Total, c.Status);
                    var row = grid.Rows[rowIndex];
                    row.DefaultCellStyle.BackColor = c.Status == "OK" ? Color.LightGreen
                        : c.Status == "PARTIAL" ? Color.LightYellow
                        : Color.MistyRose;
                }
                if (session.TextureMipIssues.Count == 0)
                {
                    lblTextureSummary.Text = $"Текстуры: {session.TextureBankCount} банк(ов), {session.TextureCount} шт. — все mip-уровни согласованы.";
                    lblTextureSummary.ForeColor = Color.DarkGreen;
                }
                else
                {
                    lblTextureSummary.Text = $"Текстуры: {session.TextureBankCount} банк(ов), {session.TextureCount} шт. — " +
                        $"{session.TextureMipIssues.Count} с несогласованным mip-уровнем (будут DEFAULTALPHA или риск вылета):";
                    lblTextureSummary.ForeColor = Color.DarkRed;
                    foreach (var t in session.TextureMipIssues)
                    {
                        int rowIndex = textureGrid.Rows.Add($"0x{t.Key:X8}", t.TextureName, $"{t.Width}x{t.Height} {t.Compression}", t.DeclaredMipmaps, t.ImpliedMipmaps);
                        textureGrid.Rows[rowIndex].DefaultCellStyle.BackColor = Color.MistyRose;
                    }
                }

                if (session.IsReplace)
                    Log($"РЕЖИМ ЗАМЕНЫ: {session.Name} уже есть в списке игры — геометрия/текстуры будут заменены на месте.");
                Log("Проверка завершена. Ничего на диске не изменено.");
                btnApply.Enabled = true;
            }
            catch (Exception ex)
            {
                Log("ОШИБКА: " + ex.Message);
                MessageBox.Show(this, ex.Message, "Ошибка проверки", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
            finally
            {
                btnAnalyze.Enabled = true;
            }
        }

        private void RunApply()
        {
            if (session == null) return;

            string confirmText = session.IsReplace
                ? $"Будет изменён GlobalB.lzc (с бэкапом) и ПЕРЕЗАПИСАНЫ геометрия/текстуры машины {session.Name} " +
                  $"в:\n{session.GameRoot}\n\nОригинальный вид {session.Name} будет сохранён в бэкап, но пропадёт из игры " +
                  $"до восстановления.\n\nПродолжить?"
                : $"Будет изменён GlobalB.lzc (с бэкапом) и создана папка CARS\\{session.Name} в:\n{session.GameRoot}\n\nПродолжить?";
            var confirm = MessageBox.Show(this, confirmText,
                "Подтверждение установки", MessageBoxButtons.YesNo, MessageBoxIcon.Question);
            if (confirm != DialogResult.Yes) return;

            btnApply.Enabled = false;
            btnAnalyze.Enabled = false;
            try
            {
                Log("--- Установка ---");
                string artifactsDir = chkSnapshot.Checked && !string.IsNullOrWhiteSpace(txtArtifactsDir.Text) ? txtArtifactsDir.Text : null;
                string gitRepo = chkGitCommit.Checked && !string.IsNullOrWhiteSpace(txtGitRepo.Text) ? txtGitRepo.Text : null;
                var result = Installer.Apply(session, artifactsDir, chkGitCommit.Checked, gitRepo, force: false, log: Log);
                Log($"Готово. Бэкап: {result.BackupPath}");
                Log($"Установлено в: {result.InstalledFolder}");
                Log("Появится ли машина в списке Quick Race / Customize Ride — зависит от отдельной");
                Log("захардкоженной границы в CarStoreAddonPrototype.cpp (этот инструмент её не трогает).");
                MessageBox.Show(this, "Установка завершена. См. журнал для деталей и предупреждений.", "Готово", MessageBoxButtons.OK, MessageBoxIcon.Information);
            }
            catch (Exception ex)
            {
                Log("ОШИБКА: " + ex.Message);
                MessageBox.Show(this, ex.Message, "Ошибка установки", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
            finally
            {
                btnAnalyze.Enabled = true;
            }
        }
    }
}
