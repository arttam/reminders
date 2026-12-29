#include "dapi.h"

#include "Dapi_Impl.h"

Dapi::Dapi() noexcept
    : impl(new Dapi_Impl)
{
}

Dapi::~Dapi() = default;

CallStatus Dapi::init(const char* dbPath)
{
	return impl->init(dbPath);
}

CallStatus Dapi::createReminders() const
{
	return impl->createReminders();
}

bool Dapi::valid() const
{
	return impl->valid();
}

CallResult<std::vector<int>> Dapi::getFieldsMaxLen() const
{
	return impl->getFieldsMaxLen();
}

CallResult<Reminders> Dapi::select(const std::string& order, std::optional<Filter> filter) const
{
	return impl->select(order, std::move(filter));
}

CallStatus Dapi::insert(const Reminder& reminder) const
{
	return impl->insert(reminder);
}

std::string Dapi::createHash(const std::string& password) const
{
	return impl->createHash(password);
}

CallResult<bool> Dapi::checkPassword(int rowId, const std::string& password) const
{
	return impl->checkPassword(rowId, password);
}

CallStatus Dapi::update(int rowId, const std::unordered_map<std::string, std::string>& values) const
{
	return impl->update(rowId, values);
}

CallStatus Dapi::update(const Filter& filter, const std::unordered_map<std::string, std::string>& values) const
{
	return impl->update(filter, values);
}

CallStatus Dapi::deleteById(int rowId) const
{
	return impl->deleteById(rowId);
}

CallStatus Dapi::deleteByFilter(const Filter& filter) const
{
	return impl->deleteByFilter(filter);
}

CallResult<Reminders> Dapi::getAll() const
{
	return impl->select();
}
