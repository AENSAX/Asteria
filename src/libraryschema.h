#pragma once
class QSqlDatabase;
namespace LibrarySchema
{
inline constexpr int FormatVersion = 5;
// Initializes an empty library or opens format 5. Other formats remain untouched.
void initialize(QSqlDatabase &database);
} // namespace LibrarySchema
