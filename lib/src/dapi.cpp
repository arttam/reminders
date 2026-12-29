#include "dapi.h"

#include "Dapi_Impl.h"

Dapi::Dapi() noexcept
    : impl(new Dapi_Impl)
{
}

Dapi::~Dapi() = default;

bool Dapi::init(const char* dbPath)
{
	return impl->init(dbPath);
}

bool Dapi::createReminders() const
{
	return impl->createReminders();
}

const std::vector<std::string>& Dapi::errors() const
{
	return impl->errors();
}

bool Dapi::valid() const
{
	return impl->valid();
}

std::vector<int> Dapi::getFieldsMaxLen() const
{
	return impl->getFieldsMaxLen();
}

Reminders Dapi::select(const std::string& order, std::optional<Filter> filter) const
{
	return impl->select(order, std::move(filter));
}

bool Dapi::insert(const Reminder& reminder) const
{
	return impl->insert(reminder);
}

std::string Dapi::createHash(const std::string& password) const
{
	return impl->createHash(password);
}

bool Dapi::checkPassword(int rowId, const std::string& password) const
{
	return impl->checkPassword(rowId, password);
}

bool Dapi::update(int rowId, const std::unordered_map<std::string, std::string>& values) const
{
	return impl->update(rowId, values);
}

bool Dapi::update(const Filter& filter, const std::unordered_map<std::string, std::string>& values) const
{
	return impl->update(filter, values);
}

bool Dapi::deleteById(int rowId) const
{
	return impl->deleteById(rowId);
}

bool Dapi::deleteByFilter(const Filter& filter) const
{
	return impl->deleteByFilter(filter);
}

Reminders Dapi::getAll() const
{
	return impl->select();
}
