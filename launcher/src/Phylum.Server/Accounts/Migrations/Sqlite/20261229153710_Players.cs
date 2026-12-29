using System;
using Microsoft.EntityFrameworkCore.Migrations;

#nullable disable

namespace Phylum.Server.Accounts.Migrations.Sqlite
{
    /// <inheritdoc />
    public partial class Players : Migration
    {
        /// <inheritdoc />
        protected override void Up(MigrationBuilder migrationBuilder)
        {
            migrationBuilder.AddColumn<DateTime>(
                name: "AwayUntil",
                table: "Accounts",
                type: "TEXT",
                nullable: true);

            migrationBuilder.AddColumn<long>(
                name: "OnlineSeconds",
                table: "Accounts",
                type: "INTEGER",
                nullable: false,
                defaultValue: 0L);

            migrationBuilder.CreateTable(
                name: "History",
                columns: table => new
                {
                    Id = table.Column<long>(type: "INTEGER", nullable: false)
                        .Annotation("Sqlite:Autoincrement", true),
                    AccountId = table.Column<int>(type: "INTEGER", nullable: false),
                    At = table.Column<DateTime>(type: "TEXT", nullable: false),
                    Kind = table.Column<string>(type: "TEXT", maxLength: 20, nullable: false),
                    By = table.Column<string>(type: "TEXT", maxLength: 64, nullable: false),
                    Text = table.Column<string>(type: "TEXT", maxLength: 200, nullable: true),
                    Until = table.Column<DateTime>(type: "TEXT", nullable: true)
                },
                constraints: table =>
                {
                    table.PrimaryKey("PK_History", x => x.Id);
                    table.ForeignKey(
                        name: "FK_History_Accounts_AccountId",
                        column: x => x.AccountId,
                        principalTable: "Accounts",
                        principalColumn: "Id",
                        onDelete: ReferentialAction.Cascade);
                });

            migrationBuilder.CreateTable(
                name: "Numbers",
                columns: table => new
                {
                    AccountId = table.Column<int>(type: "INTEGER", nullable: false),
                    TakenAt = table.Column<DateTime>(type: "TEXT", nullable: false),
                    Level = table.Column<int>(type: "INTEGER", nullable: false),
                    Experience = table.Column<long>(type: "INTEGER", nullable: false),
                    Dna = table.Column<long>(type: "INTEGER", nullable: false),
                    Heroes = table.Column<int>(type: "INTEGER", nullable: false),
                    LevelsFinished = table.Column<int>(type: "INTEGER", nullable: false),
                    Seconds = table.Column<long>(type: "INTEGER", nullable: false),
                    Deaths = table.Column<long>(type: "INTEGER", nullable: false),
                    Minions = table.Column<long>(type: "INTEGER", nullable: false),
                    Lieutenants = table.Column<long>(type: "INTEGER", nullable: false),
                    Bosses = table.Column<long>(type: "INTEGER", nullable: false),
                    DamageDealt = table.Column<long>(type: "INTEGER", nullable: false),
                    DamageTaken = table.Column<long>(type: "INTEGER", nullable: false),
                    Healing = table.Column<long>(type: "INTEGER", nullable: false),
                    PvpSeconds = table.Column<long>(type: "INTEGER", nullable: false),
                    Wins = table.Column<long>(type: "INTEGER", nullable: false),
                    Losses = table.Column<long>(type: "INTEGER", nullable: false),
                    PlayerKills = table.Column<long>(type: "INTEGER", nullable: false),
                    PvpDeaths = table.Column<long>(type: "INTEGER", nullable: false)
                },
                constraints: table =>
                {
                    table.PrimaryKey("PK_Numbers", x => x.AccountId);
                    table.ForeignKey(
                        name: "FK_Numbers_Accounts_AccountId",
                        column: x => x.AccountId,
                        principalTable: "Accounts",
                        principalColumn: "Id",
                        onDelete: ReferentialAction.Cascade);
                });

            migrationBuilder.CreateTable(
                name: "Visits",
                columns: table => new
                {
                    Id = table.Column<long>(type: "INTEGER", nullable: false)
                        .Annotation("Sqlite:Autoincrement", true),
                    AccountId = table.Column<int>(type: "INTEGER", nullable: false),
                    Fleet = table.Column<string>(type: "TEXT", maxLength: 64, nullable: false),
                    From = table.Column<DateTime>(type: "TEXT", nullable: false),
                    Until = table.Column<DateTime>(type: "TEXT", nullable: false)
                },
                constraints: table =>
                {
                    table.PrimaryKey("PK_Visits", x => x.Id);
                    table.ForeignKey(
                        name: "FK_Visits_Accounts_AccountId",
                        column: x => x.AccountId,
                        principalTable: "Accounts",
                        principalColumn: "Id",
                        onDelete: ReferentialAction.Cascade);
                });

            migrationBuilder.CreateIndex(
                name: "IX_History_AccountId",
                table: "History",
                column: "AccountId");

            migrationBuilder.CreateIndex(
                name: "IX_History_Kind_At",
                table: "History",
                columns: new[] { "Kind", "At" });

            migrationBuilder.CreateIndex(
                name: "IX_Visits_AccountId",
                table: "Visits",
                column: "AccountId");

            migrationBuilder.CreateIndex(
                name: "IX_Visits_Until",
                table: "Visits",
                column: "Until");

            // The bans from before belong into the history too. Who gave them, nobody wrote down
            migrationBuilder.Sql("""
                INSERT INTO "History" ("AccountId", "At", "Kind", "By", "Text", "Until") SELECT "AccountId", "From", 'Banned', '(not recorded)', NULLIF("Reason", ''), "Until" FROM "Bans";
                INSERT INTO "History" ("AccountId", "At", "Kind", "By") SELECT "AccountId", "LiftedAt", 'Unbanned', '(not recorded)' FROM "Bans" WHERE "LiftedAt" IS NOT NULL;
                """);
        }

        /// <inheritdoc />
        protected override void Down(MigrationBuilder migrationBuilder)
        {
            migrationBuilder.DropTable(
                name: "History");

            migrationBuilder.DropTable(
                name: "Numbers");

            migrationBuilder.DropTable(
                name: "Visits");

            migrationBuilder.DropColumn(
                name: "AwayUntil",
                table: "Accounts");

            migrationBuilder.DropColumn(
                name: "OnlineSeconds",
                table: "Accounts");
        }
    }
}
